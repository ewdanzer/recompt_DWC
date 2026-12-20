// ydie: an `interpret` region that runs where its module loaded it (regions.txt with source = run address), such as
// hand-written code inside the ITCM autoload. The code below is hand-assembled; it is not taken from any game.
#include <unistd.h>

#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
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
    const auto dir = std::filesystem::temp_directory_path() / ("ntr_recomp_regions_" + std::to_string(getpid()));
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);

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

int main() {
    test_in_place_region_is_not_recompiled();
    test_in_place_region_emission();
    if (failures) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("recomp regions: ok\n");
    return 0;
}
