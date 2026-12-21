// ntr-recomp CLI: recompile the ARM9 code of a user-supplied ROM to C.
//
//   ntr-recomp --rom game.nds --config game/config/cfie --out build/recomp_generated [--report report.txt]
//
// --wasm <file> writes a WebAssembly module instead of C (WasmGame::save, laid out for tests: see test_env).
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <map>
#include <string>

#include "ntr/rom.hpp"
#include "recomp/recomp.hpp"
#include "recomp/wasm.hpp"

// ydie: --wasm. In a browser the engine calls emit_wasm itself, with its own addresses; these are the ones that
// tests/difftest/wasm_host.mjs uses.
static recomp::WasmEnv test_env(const recomp::Program& program) {
    recomp::WasmEnv env;
    env.cpu = 0x100;
    env.read_pages = 0x400000;
    env.write_pages = 0x800000;
    env.table_base = 1;
    env.names = true;
    for (const recomp::Hook& h : program.config.hooks) env.hooks[h.replacement] = 0;
    return env;
}

static size_t write_wasm(const recomp::Program& program, const recomp::Analysis& analysis, const std::string& path) {
    const recomp::WasmGame game = recomp::emit_wasm(program, analysis, test_env(program));
    const std::vector<uint8_t> blob = game.save();
    std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char*>(blob.data()), std::streamsize(blob.size()));
    std::printf("wasm: %u functions, %zu instructions, %zu return sites, %zu bytes of module\n", game.function_count,
                game.instructions, game.sites.size(), game.module.size());
    return blob.size();
}

// Test mode: recompile a raw code blob (used by the differential tests).
// --raw-funcs lists one "<hex addr> <a|t>" entry per line; --raw-whole marks a `whole` block.
static int run_raw(const std::string& blob, uint32_t base, const std::string& funcs, const std::string& out_dir,
                   const recomp::WholeBlock& whole, const std::string& wasm) {
    std::ifstream b(blob, std::ios::binary);
    std::ifstream f(funcs);
    if (!b || !f || (out_dir.empty() && wasm.empty())) {
        std::fprintf(stderr, "raw mode needs --raw <bin> --raw-base <hex> --raw-funcs <file> --out <dir>\n");
        return 2;
    }
    recomp::Program program;
    recomp::Module m;
    m.id = recomp::kModMain;
    m.name = "main";
    m.base = base;
    m.data.assign(std::istreambuf_iterator<char>(b), {});
    program.modules.push_back(std::move(m));
    if (whole.size) program.whole.push_back(whole);
    std::string addr, mode;
    while (f >> addr >> mode) {
        recomp::FunctionSeed s;
        s.module = recomp::kModMain;
        s.addr = uint32_t(std::stoul(addr, nullptr, 16));
        s.thumb = mode == "t";
        program.config.functions.push_back(s);
    }
    recomp::Analysis analysis = recomp::analyze(program);
    if (!wasm.empty()) return write_wasm(program, analysis, wasm) ? 0 : 1;
    recomp::EmitOptions opt;
    opt.shards = 1;
    recomp::EmitStats st = recomp::emit_c(program, analysis, out_dir, opt);
    std::printf("raw: %zu functions, %zu instructions\n", st.functions, st.instructions);
    return 0;
}

int main(int argc, char** argv) {
    std::string rom_path, config_dir, out_dir, report_path, raw_path, raw_funcs, wasm_path;
    uint32_t raw_base = 0;
    recomp::WholeBlock raw_whole;
    bool allow_unknown = false;
    for (int i = 1; i < argc; i++) {
        auto next = [&]() -> std::string { return i + 1 < argc ? argv[++i] : ""; };
        if (!std::strcmp(argv[i], "--rom")) rom_path = next();
        else if (!std::strcmp(argv[i], "--config")) config_dir = next();
        else if (!std::strcmp(argv[i], "--out")) out_dir = next();
        else if (!std::strcmp(argv[i], "--report")) report_path = next();
        else if (!std::strcmp(argv[i], "--wasm")) wasm_path = next();
        else if (!std::strcmp(argv[i], "--allow-unknown-rom")) allow_unknown = true;
        else if (!std::strcmp(argv[i], "--raw")) raw_path = next();
        else if (!std::strcmp(argv[i], "--raw-base")) raw_base = uint32_t(std::stoul(next(), nullptr, 16));
        else if (!std::strcmp(argv[i], "--raw-funcs")) raw_funcs = next();
        else if (!std::strcmp(argv[i], "--raw-whole")) {  // <hex addr> <hex size>
            raw_whole.base = uint32_t(std::stoul(next(), nullptr, 16));
            raw_whole.size = uint32_t(std::stoul(next(), nullptr, 16));
        }
    }
    if (!raw_path.empty()) return run_raw(raw_path, raw_base, raw_funcs, out_dir, raw_whole, wasm_path);
    if (rom_path.empty() || config_dir.empty() || (out_dir.empty() && wasm_path.empty())) {
        std::fprintf(stderr, "usage: ntr-recomp --rom <rom.nds> --config <game/config/xxxx> --out <dir> [--report <file>]\n");
        return 2;
    }

    try {
        auto t0 = std::chrono::steady_clock::now();
        ntr::Rom rom = ntr::Rom::open(rom_path);
        const ntr::KnownRom* known = ntr::find_known_rom(rom.sha1());
        if (!known || !known->supported) {
            std::fprintf(stderr, "%s: not a supported dump (sha1 %s)\n", rom_path.c_str(), ntr::to_hex(rom.sha1()).c_str());
            if (!allow_unknown) return 1;
        }

        recomp::Program program = recomp::load_program(rom);
        recomp::load_regions(program, config_dir);
        program.config = recomp::load_config(program, config_dir);
        recomp::Analysis analysis = recomp::analyze(program);

        if (!wasm_path.empty()) {
            write_wasm(program, analysis, wasm_path);
            const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
            std::printf("wrote %s in %.2fs\n", wasm_path.c_str(), secs);
            return 0;
        }

        size_t warn_fns = 0, undefined = 0, tables = 0;
        auto count = [&](const recomp::Function& f) {
            if (!f.warnings.empty()) warn_fns++;
            for (const auto& [a, in] : f.instrs) {
                if (in.flow == recomp::Flow::Undefined) undefined++;
                if (in.flow == recomp::Flow::JumpTable) tables++;
            }
        };
        for (const auto& f : analysis.functions) count(f);
        for (const auto& b : analysis.blocks) {
            if (!b.warnings.empty()) warn_fns++;
            for (const auto& f : b.parts) count(f);
        }

        recomp::EmitStats stats = recomp::emit_c(program, analysis, out_dir);
        double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        std::printf("functions: %zu (%zu seeded, %zu discovered), instructions: %zu, jump tables: %zu\n",
                    stats.functions, program.config.functions.size(), analysis.discovered, stats.instructions, tables);
        std::printf("functions with warnings: %zu, undefined instructions reached: %zu, global warnings: %zu\n", warn_fns,
                    undefined, analysis.warnings.size());
        for (const auto& b : analysis.blocks)
            std::printf("whole block %s: %zu parts\n", b.c_name().c_str(), b.parts.size());
        for (const auto& f : analysis.functions)
            if (!f.restores.empty()) std::printf("coroutine %s: goes on at %zu places\n", f.c_name().c_str(), f.resumes.size());
        std::printf("wrote %zu files to %s in %.2fs\n", stats.files, out_dir.c_str(), secs);

        if (!report_path.empty()) {
            std::ofstream r(report_path);
            for (const auto& w : analysis.warnings) r << "global: " << w << "\n";
            for (const auto& f : analysis.functions)
                for (const auto& w : f.warnings) r << f.c_name() << ": " << w << "\n";
            for (const auto& b : analysis.blocks)
                for (const auto& w : b.warnings) r << b.c_name() << ": " << w << "\n";
        }
        return 0;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "error: %s\n", e.what());
        return 3;
    }
}
