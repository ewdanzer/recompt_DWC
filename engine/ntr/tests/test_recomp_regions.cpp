// ydie: regions that run where their module loaded them (regions.txt with source = run address), such as hand-written
// code inside the ITCM autoload: `interpret` (left to the interpreter) and `whole` (recompiled with its inner
// calls and jumps kept to itself; difftest.py checks what the result does). The code below is hand-assembled; it is not taken from any game.
#include <unistd.h>

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

#include "recomp/recomp.hpp"

static int failures = 0;
#define CHECK(cond)                                                       \
    do {                                                                  \
        if (!(cond)) {                                                    \
            std::fprintf(stderr, "%s:%d: CHECK(%s)\n", __FILE__, __LINE__, #cond); \
            failures++;                                                   \
        }                                                                 \
    } while (0)

static constexpr uint32_t kMain = 0x02000000, kItcm = 0x01FF8000, kAsm = kItcm + 0x20;

static void put32(std::vector<uint8_t>& d, uint32_t off, uint32_t v) {
    for (int i = 0; i < 4; i++) d[off + i] = uint8_t(v >> (8 * i));
}

static recomp::Program program() {
    recomp::Program p;
    recomp::Module main;
    main.id = recomp::kModMain;
    main.name = "main";
    main.base = kMain;
    main.data.assign(0x100, 0);
    put32(main.data, 0x0, 0xE92D4000);  // push {lr}
    put32(main.data, 0x4, 0xEBFFE005);  // bl kAsm (hand-written: interpreted)
    put32(main.data, 0x8, 0xEBFFDFFC);  // bl kItcm (ordinary ITCM code: recompiled)
    put32(main.data, 0xC, 0xE8BD8000);  // pop {pc}
    recomp::Module itcm;
    itcm.id = recomp::kModItcm;
    itcm.name = "itcm";
    itcm.base = kItcm;
    itcm.data.assign(0x80, 0);
    for (uint32_t off : {0x0u, 0x20u, 0x40u}) put32(itcm.data, off, 0xE12FFF1E);  // bx lr
    recomp::Module rg;  // as load_regions builds it for "itcm_asm itcm 01ff8020 60 01ff8020 interpret"
    rg.id = recomp::kModRegionBase;
    rg.name = "itcm_asm";
    rg.parent = recomp::kModItcm;
    rg.interpret = true;
    rg.base = kAsm;
    rg.data.assign(itcm.data.begin() + 0x20, itcm.data.end());
    p.modules.push_back(std::move(main));
    p.modules.push_back(std::move(itcm));
    p.modules.push_back(std::move(rg));
    for (auto [mod, addr] : {std::pair{recomp::kModMain, kMain}, std::pair{recomp::kModItcm, kItcm},
                             std::pair{recomp::kModItcm, kAsm}, std::pair{recomp::kModItcm, kAsm + 0x20}}) {
        recomp::FunctionSeed s;
        s.module = mod;
        s.addr = addr;
        s.size = 4;
        p.config.functions.push_back(s);
    }
    return p;
}

static std::filesystem::path temp_dir() {
    const auto dir = std::filesystem::temp_directory_path() / ("ntr_recomp_regions_" + std::to_string(getpid()));
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    return dir;
}

static std::string read_all(const std::filesystem::path& p) {
    std::ifstream f(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(f), {}};
}

// The parent module's functions inside the region are not recompiled, so every call into it reaches the runtime,
// which interprets it.
static void test_in_place_region_is_not_recompiled() {
    const recomp::Program p = program();
    const recomp::Analysis a = recomp::analyze(p);
    CHECK(a.find(recomp::kModMain, kMain) != nullptr);
    CHECK(a.find(recomp::kModItcm, kItcm) != nullptr);
    CHECK(a.find(recomp::kModItcm, kAsm) == nullptr);
    CHECK(a.find(recomp::kModItcm, kAsm + 0x20) == nullptr);
}

// The call from main goes through ntr_call; the region is listed as interpreted, with no probe words (it is the very
// code the ITCM holds) and without a warning that it cannot be told apart from the ITCM.
static void test_in_place_region_emission() {
    const recomp::Program p = program();
    const recomp::Analysis a = recomp::analyze(p);
    const auto dir = temp_dir();
    const auto log = dir / "stderr.txt";
    std::fflush(stderr);
    const int saved = dup(2);
    std::FILE* lf = std::fopen(log.c_str(), "w");
    dup2(fileno(lf), 2);
    recomp::emit_c(p, a, dir, recomp::EmitOptions{1});
    std::fflush(stderr);
    dup2(saved, 2);
    close(saved);
    std::fclose(lf);

    const std::string code = read_all(dir / "funcs_000.c"), table = read_all(dir / "func_table.c"),
                      warnings = read_all(log);
    CHECK(code.find("ntr_call(c, 0x01FF8020u);") != std::string::npos);
    CHECK(code.find("fn_itcm_01ff8000(c);") != std::string::npos);
    CHECK(code.find("fn_itcm_01ff8020") == std::string::npos);
    CHECK(table.find("{500, 0x1ff8020u, 0x60u, NTR_OVERLAY_INTERPRET, 0, {0}, {0}},") != std::string::npos);
    CHECK(warnings.find("cannot be told apart") == std::string::npos);
    if (!warnings.empty()) std::fprintf(stderr, "  emitter said: %s", warnings.c_str());
    std::filesystem::remove_all(dir);
}

// The same program with its regions read from `line` of a regions.txt.
static recomp::Program program_with(const std::string& line) {
    recomp::Program p = program();
    p.modules.pop_back();
    const auto dir = temp_dir();
    std::ofstream(dir / "regions.txt") << line << "\n";
    recomp::load_regions(p, dir);
    std::filesystem::remove_all(dir);
    return p;
}

static bool rejected(const std::string& line) {
    try {
        program_with(line);
    } catch (const std::runtime_error&) {
        return true;
    }
    return false;
}

// A `whole` block is recompiled: calls from outside are linked to its entries, which run one shared loop, and the
// runtime hears of no region. Its code is the module's own, so it cannot be a copy, nor interpreted as well.
static void test_whole_block() {
    const recomp::Program p = program_with("itcm_asm itcm 01ff8020 60 01ff8020 whole");
    CHECK(p.modules.size() == 2);
    CHECK(p.whole.size() == 1);
    const recomp::Analysis a = recomp::analyze(p);
    CHECK(a.find(recomp::kModItcm, kItcm) != nullptr);
    CHECK(a.find(recomp::kModItcm, kAsm) != nullptr);
    CHECK(a.blocks.size() == 1 && a.blocks[0].parts.size() == 2 && a.blocks[0].warnings.empty());

    const auto dir = temp_dir();
    recomp::emit_c(p, a, dir, recomp::EmitOptions{1});
    const std::string code = read_all(dir / "funcs_000.c"), table = read_all(dir / "func_table.c");
    CHECK(code.find("; fn_itcm_01ff8020(c);") != std::string::npos);
    CHECK(code.find("fn_itcm_01ff8020_whole(c, 0x01FF8020u);") != std::string::npos);
    CHECK(code.find("fn_itcm_01ff8020_whole(c, 0x01FF8040u);") != std::string::npos);
    CHECK(code.find("ntr_call(") == std::string::npos);
    CHECK(table.find("ntr_recomp_overlay_count = 0;") != std::string::npos);
    std::filesystem::remove_all(dir);

    CHECK(rejected("itcm_asm itcm 01ff8020 60 01ffa000 whole"));
    CHECK(rejected("itcm_asm itcm 01ff8020 60 01ff8020 whole interpret"));
    CHECK(rejected("itcm_asm itcm 01ff8020 60 01ff8020 entire"));
    CHECK(rejected("itcm_asm itcm 01ff8020 70 01ff8020 whole"));
}

// `cost=N` makes the block's code count N hundredths of a cycle per instruction, rounded for each straight run of
// them; the code around it keeps the usual one cycle.
static void test_whole_block_cost() {
    const auto emitted = [](const std::string& flags) {
        const recomp::Program p = program_with("itcm_asm itcm 01ff8020 60 01ff8020 " + flags);
        const auto dir = temp_dir();
        recomp::emit_c(p, recomp::analyze(p), dir, recomp::EmitOptions{1});
        const std::string code = read_all(dir / "funcs_000.c");
        std::filesystem::remove_all(dir);
        return code;
    };
    const auto count = [](const std::string& code, const std::string& text) {
        size_t n = 0;
        for (size_t at = 0; (at = code.find(text, at)) != std::string::npos; at += text.size()) n++;
        return n;
    };
    const std::string plain = emitted("whole"), costly = emitted("whole cost=340");
    // The block's two routines are one instruction each: 1 cycle, then 3.4, which rounds to 3.
    CHECK(count(plain, "c->cycles += 3;") == 0);
    CHECK(count(costly, "c->cycles += 3;") == 2);
    CHECK(count(costly, "c->cycles += 1;") + 2 == count(plain, "c->cycles += 1;"));
    CHECK(emitted("whole cost=100") == plain);

    for (const char* bad : {"whole cost=", "whole cost=0", "whole cost=1x", "whole cost=-5", "whole cost=99999999999",
                            "interpret cost=200", "cost=200"})
        CHECK(rejected(std::string("itcm_asm itcm 01ff8020 60 01ff8020 ") + bad));
}

int main() {
    test_in_place_region_is_not_recompiled();
    test_in_place_region_emission();
    test_whole_block();
    test_whole_block_cost();
    if (failures) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("recomp regions: ok\n");
    return 0;
}
