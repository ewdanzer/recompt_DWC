// test_game_module <libydie_game.so>: the game recompiled from the user's ROM loads, finds every hook it needs, and
// describes the 22 overlays that share the slot at 0x02112D80 and the code regions of config/ydie/regions.txt.
#include <cstdio>
#include <set>
#include <string>

#include "game_module.hpp"

static int failures = 0;
#define CHECK(cond)                                                                \
    do {                                                                           \
        if (!(cond)) {                                                             \
            std::fprintf(stderr, "%s:%d: CHECK(%s)\n", __FILE__, __LINE__, #cond); \
            failures++;                                                            \
        }                                                                          \
    } while (0)

static const NtrFuncEntry* find(const ntr::GameCode& code, uint16_t module, uint32_t addr) {
    for (size_t i = 0; i < code.function_count; i++)
        if (code.functions[i].module == module && (code.functions[i].addr & ~1u) == addr) return &code.functions[i];
    return nullptr;
}

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: test_game_module <libydie_game.so>\n");
        return 2;
    }
    {
        ydie::GameModule missing;
        std::string error;
        CHECK(!missing.load("/nonexistent/libydie_game.so", error));
        CHECK(error.find("cannot load") != std::string::npos);
    }

    ydie::GameModule m;
    std::string error;
    if (!m.load(argv[1], error)) {
        std::fprintf(stderr, "%s\n", error.c_str());
        return 1;
    }
    const ntr::GameCode& code = m.code();
    std::printf("%zu functions, %zu overlays\n", code.function_count, code.overlay_count);

    CHECK(code.overlay_count == 23);  // 22 overlays and one region
    std::set<uint32_t> ids;
    int regions = 0;
    for (size_t i = 0; i < code.overlay_count; i++) {
        const NtrOverlayInfo& o = code.overlays[i];
        CHECK(o.nprobes <= 4);
        if (o.id >= 500) {  // regions (ntr-recomp numbers them from 500)
            // itcm_asm: the hand-written ITCM code runs on the interpreter. It is the very code the ITCM holds, so it
            // needs no probe words to be resident.
            regions++;
            CHECK(o.id == 500 && o.base == 0x01FF8320 && o.size == 0x689C);
            CHECK(o.flags == NTR_OVERLAY_INTERPRET);
            CHECK(o.nprobes == 0);
            std::printf("  region %u at 0x%08X size 0x%X%s\n", o.id - 500, o.base, o.size,
                        o.flags & NTR_OVERLAY_INTERPRET ? " interpret" : "");
            continue;
        }
        ids.insert(o.id);
        CHECK(o.base == 0x02112D80);
        CHECK(o.flags == 0);
        // Every overlay with code can be told resident by its probe words (ov020 has 0x20 bytes and no code).
        if (o.id != 20) CHECK(o.nprobes >= 1);
        std::printf("  ov%03u size 0x%-6X probes %u\n", o.id, o.size, o.nprobes);
    }
    CHECK(ids.size() == 22 && *ids.begin() == 0 && *ids.rbegin() == 21);
    CHECK(regions == 1);

    // The entry point and some functions this port relies on.
    const NtrFuncEntry* start = find(code, NTR_MODULE_MAIN, 0x02000800);
    CHECK(start && start->fn);
    CHECK(find(code, NTR_MODULE_MAIN, 0x02043118));            // FS_LoadOverlay
    CHECK(find(code, NTR_MODULE_ITCM, 0x01FF8000));            // OS_IrqHandler (hooked)
    CHECK(find(code, NTR_MODULE_ITCM, 0x01FF82B8));            // ITCM code before the hand-written block
    CHECK(!find(code, NTR_MODULE_ITCM, 0x01FF8320));           // the hand-written block: interpreted, not recompiled
    CHECK(!find(code, NTR_MODULE_ITCM, 0x01FFEA28));
    CHECK(find(code, NTR_MODULE_OVERLAY(9), 0x02123578));      // the Thumb switch with a rebased index

    if (failures) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    return 0;
}
