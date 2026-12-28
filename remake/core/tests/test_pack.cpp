// Art packs: pack.json, anim.json and the PNG header (remake/packs/README.md).
#include <cstdio>
#include <string>

#include "pack.hpp"

using namespace remake::core;

static int failures = 0;
#define CHECK(cond)                                                                    \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                                \
        }                                                                              \
    } while (0)

namespace {

const char* kManifest = R"({"format": 1, "name": "Soft Light", "version": "1.2", "author": "Someone",
    "license": "CC-BY-4.0", "species": ["koromon", "botamon", "newmon"]})";

// The extractor's format (remake-extract's anim.json): cells in original texels, the sheet at scale_hd.
const char* kAnim = R"({"scale_hd": 4, "cells": [
    {"x": 0, "y": 0, "w": 16, "h": 16, "origin_x": 8, "origin_y": 12},
    {"x": 17, "y": 0, "w": 16, "h": 20, "origin_x": -2, "origin_y": 0}],
  "animations": [{"frames": [{"cell": 0, "duration": 8}, {"cell": 1, "duration": 0}]}, {"frames": [{"cell": 1, "duration": 3}]}]})";

bool has_words(const std::string& error, std::initializer_list<const char*> words) {
    bool all = true;
    for (const char* w : words) all = all && error.find(w) != std::string::npos;
    if (!all) std::fprintf(stderr, "expected an error with those words, got \"%s\"\n", error.c_str());
    return all;
}

bool manifest_fails(const std::string& text, std::initializer_list<const char*> words) {
    std::string error;
    return !read_pack_manifest(text, error) && has_words(error, words);
}

bool anim_fails(const std::string& text, std::initializer_list<const char*> words) {
    std::string error;
    return !read_anim(text, error) && has_words(error, words);
}

std::string manifest_with(const std::string& member) {
    return R"({"format": 1, "version": "1", "author": "A", "license": "L", "species": ["botamon"], )" + member + "}";
}

void test_manifest() {
    std::string error;
    const auto m = read_pack_manifest(kManifest, error);
    CHECK(m && m->name == "Soft Light" && m->version == "1.2" && m->author == "Someone" && m->license == "CC-BY-4.0");
    CHECK(m && m->species == std::vector<std::string>({"koromon", "botamon", "newmon"}));
    if (!m) std::fprintf(stderr, "%s\n", error.c_str());
}

void test_bad_manifests() {
    CHECK(manifest_fails("{\"format\": 1,", {"pack.json", "line"}));
    CHECK(manifest_fails(R"({"format": 1, "name": "N", "version": "1", "author": "A", "species": []})",
                         {"pack.json", "required license"}));
    CHECK(manifest_fails(manifest_with(R"("name": "N", "url": "x")"), {"pack.json", "additionalProperties url"}));
    CHECK(manifest_fails(R"({"format": 2, "name": "N"})", {"pack.json", "format 2", "newer"}));
    CHECK(manifest_fails(R"({"format": 1, "name": "N", "version": "1", "author": "A", "license": "L",
        "species": ["../botamon"]})", {"species[0]", "pattern"}));
    CHECK(manifest_fails(R"({"format": 1, "name": "N", "version": "1", "author": "A", "license": "L",
        "species": ["botamon", "koromon", "botamon"]})", {"species", "botamon", "twice"}));
    CHECK(manifest_fails(R"({"format": 1, "name": "N", "version": "1", "author": "A", "license": "L",
        "species": []})", {"species", "empty"}));
    CHECK(manifest_fails(manifest_with(R"("name": "")"), {"name", "empty"}));
    CHECK(manifest_fails(manifest_with(R"("name": "a\u0007b")"), {"name", "control"}));
    CHECK(manifest_fails(manifest_with("\"name\": \"" + std::string(201, 'n') + "\""), {"name", "200"}));
    const std::string big = manifest_with("\"name\": \"" + std::string(kMaxPackTextBytes, 'n') + "\"");
    CHECK(manifest_fails(big, {"pack.json", "larger than"}));
}

// A pack of songs (docs/desenho-remake-som.md, "O jogo"): it may have no species, and names the original's songs.
void test_music_manifests() {
    const std::string head = R"({"format": 1, "name": "N", "version": "1", "author": "A", "license": "L", )";
    std::string error;
    auto m = read_pack_manifest(head + R"("music": ["SEQ_N_01", "SEQ_U_06"]})", error);
    CHECK(m && m->species.empty() && m->music == std::vector<std::string>({"SEQ_N_01", "SEQ_U_06"}));
    m = read_pack_manifest(head + R"("species": ["botamon"], "music": []})", error);
    CHECK(m && m->species.size() == 1 && m->music.empty());
    CHECK(manifest_fails(head + R"("music": []})", {"species", "empty"}));
    m = read_pack_manifest(head + R"("fusions": [{"a": "koromon", "b": "tokomon", "to": "numemon"}]})", error);
    CHECK(m && m->species.empty() && m->fusions.size() == 1 && m->fusions[0].to == "numemon");
    CHECK(manifest_fails(head + R"("fusions": []})", {"empty"}));
    CHECK(manifest_fails(head + R"("fusions": [{"a": "koromon", "b": "koromon", "to": "numemon"}]})", {"fusions[0]", "itself"}));
    CHECK(manifest_fails(head + R"("fusions": [{"a": "koromon", "b": "tokomon", "to": "numemon"},
        {"a": "tokomon", "b": "koromon", "to": "agumon"}]})", {"fusions[1]", "repeats"}));
    CHECK(manifest_fails(head + R"("fusions": [{"a": "koromon", "b": "tokomon"}]})", {"fusions[0]"}));
    const std::string longest(64, 'a');
    CHECK(read_pack_manifest(head + "\"species\": [\"" + longest + "\"]}", error));
    CHECK(manifest_fails(head + "\"species\": [\"" + longest + "a\"]}", {"species[0]", "64"}));
    CHECK(manifest_fails(head + R"("fusions": [{"a": "koromon", "b": "tokomon", "to": ")" + longest + "a\"}]}", {"fusions[0]", "64"}));
    CHECK(error.size() < 200);
    CHECK(manifest_fails(head.substr(0, head.size() - 2) + "}", {"species", "empty"}));
    CHECK(manifest_fails(head + R"("music": ["SEQ_N_01", "SEQ_N_01"]})", {"music", "SEQ_N_01", "twice"}));
    for (const char* bad : {"../SEQ_N_01", "seq_n_01", "SEQ_N_01.ogg", "UI_SE_005_1", "SEQ_", ""})
        CHECK(manifest_fails(head + "\"music\": [\"" + bad + "\"]}", {"music", "not a song's ID"}));
}

void test_anim() {
    std::string error;
    const auto a = read_anim(kAnim, error);
    CHECK(a && a->scale_hd == 4 && a->cells.size() == 2 && a->animations.size() == 2);
    CHECK(a && a->cells[1].x == 17 && a->cells[1].h == 20 && a->cells[1].origin_x == -2);
    CHECK(a && a->animations[0].size() == 2 && a->animations[0][1].cell == 1 && a->animations[0][0].duration == 8);
    if (!a) std::fprintf(stderr, "%s\n", error.c_str());
}

void test_bad_anims() {
    CHECK(anim_fails("[]", {"anim.json", "type object"}));
    CHECK(anim_fails(R"({"scale_hd": 4, "cells": [{"x": 0, "y": 0, "w": 1, "h": 1, "origin_x": 0, "origin_y": 0}],
        "animations": [{"frames": [{"cell": 1, "duration": 1}]}]})", {"animations[0].frames[0].cell", "no cell 1"}));
    CHECK(anim_fails(R"({"scale_hd": 4, "cells": [], "animations": []})", {"cells", "empty"}));
    CHECK(anim_fails(R"({"scale_hd": 4, "cells": [{"x": 0, "y": 0, "w": 1, "h": 1, "origin_x": 0, "origin_y": 0}],
        "animations": []})", {"animations", "empty"}));
    CHECK(anim_fails(R"({"scale_hd": 4, "cells": [{"x": 0, "y": 0, "w": 1, "h": 1, "origin_x": 0, "origin_y": 0}],
        "animations": [{"frames": []}]})", {"animations[0].frames", "empty"}));
    CHECK(anim_fails(R"({"scale_hd": 0, "cells": [], "animations": []})", {"scale_hd", "minimum 1"}));
    CHECK(anim_fails(R"({"scale_hd": 17, "cells": [], "animations": []})", {"scale_hd", "maximum 16"}));
    CHECK(anim_fails(R"({"scale_hd": 4, "cells": [{"x": 0, "y": 0, "w": 0, "h": 1, "origin_x": 0, "origin_y": 0}],
        "animations": [{"frames": [{"cell": 0, "duration": 1}]}]})", {"cells[0].w", "minimum 1"}));
    CHECK(anim_fails(R"({"scale_hd": 4, "fps": 60, "cells": [], "animations": []})", {"additionalProperties fps"}));
}

// The extractor's "battle": which animation each pose of the battle plays (docs/rom-facts.md, "Sprites dos Digimon").
void test_anim_battle_poses() {
    std::string error;
    const auto plain = read_anim(kAnim, error);
    CHECK(plain && plain->battle.empty());
    std::string text = kAnim;
    text.insert(text.size() - 1, R"(, "battle": {"idle": 0, "walk": 1, "attack": 1, "special": 0, "hurt": 1,
        "down": 0, "win": 1})");
    const auto a = read_anim(text, error);
    CHECK(a && a->battle.size() == 7 && a->battle.at("walk") == 1 && a->battle.at("down") == 0);
    if (!a) std::fprintf(stderr, "%s\n", error.c_str());
    std::string far = kAnim;
    far.insert(far.size() - 1, R"(, "battle": {"idle": 0, "walk": 1, "attack": 5, "special": 0, "hurt": 1,
        "down": 0, "win": 1})");
    CHECK(anim_fails(far, {"battle.attack", "no animation 5"}));
}

void test_cells_fit() {
    std::string error;
    const auto a = read_anim(kAnim, error);
    CHECK(a.has_value());
    if (!a) return;
    // The cells reach x 33 and y 20 in original texels.
    CHECK(cells_fit(*a, 4, 33 * 4, 20 * 4, error));
    CHECK(cells_fit(*a, 1, 33, 20, error));
    CHECK(!cells_fit(*a, 4, 33 * 4 - 1, 80, error) && has_words(error, {"cells[1]", "outside", "131x80"}));
    CHECK(!cells_fit(*a, 1, 33, 19, error) && has_words(error, {"cells[1]", "outside"}));
    CHECK(!cells_fit(*a, 1, kMaxImageSide + 1, 20, error) && has_words(error, {"larger than", "8192"}));
}

void test_png_size() {
    // Signature, IHDR length 13, "IHDR", width 300, height 2.
    const std::string head("\x89PNG\r\n\x1a\n\x00\x00\x00\x0dIHDR\x00\x00\x01\x2c\x00\x00\x00\x02", 24);
    const auto size = png_size(head);
    CHECK(size && size->width == 300 && size->height == 2);
    CHECK(!png_size(head.substr(0, 23)));
    std::string not_png = head;
    not_png[1] = 'J';
    CHECK(!png_size(not_png));
    std::string no_ihdr = head;
    no_ihdr[12] = 'X';
    CHECK(!png_size(no_ihdr));
    std::string zero = head;
    zero[19] = 0;
    zero[18] = 0;
    CHECK(!png_size(zero));
}

}  // namespace

int main() {
    test_manifest();
    test_bad_manifests();
    test_music_manifests();
    test_anim();
    test_bad_anims();
    test_anim_battle_poses();
    test_cells_fit();
    test_png_size();
    if (failures) std::fprintf(stderr, "%d check(s) failed\n", failures);
    else std::printf("pack: all checks passed\n");
    return failures ? 1 : 0;
}
