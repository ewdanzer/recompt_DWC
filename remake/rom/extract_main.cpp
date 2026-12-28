// remake-extract: reads the player's ROM for the remake. Everything it writes is derived from the ROM: it goes to
// build/ or to the game's user data folder, never into the repository.
//   remake-extract <rom> <dir> [--species <sprite_base>...]
//       <dir>/data/{species,evolutions,facilities,rules,battle,titles,hunt,shop,letters}.json (the base layer),
//       <dir>/icons/<shop record>.png in xBRZ 4x, <dir>/field/<set>/ (the hunt's items on its field) and per sprite
//       set (default: all) <dir>/sprites/<base>/, both with {sheet.png, sheet_hd.png, anim.json}
//   remake-extract <rom> <dir> --audio
//       <dir>/audio/{index.json, <ID>.qoa}: the songs and effects (audio_layer.hpp), and nothing else
//   remake-extract cells <rom> <sprite_base> <dir>
//       every cell of digimon/<base>_{main,sub} as <side>_<NNN>.png
//   remake-extract wav <audio folder> <ID> <file.wav>
//       one of --audio's tracks as a WAV, a loop played twice (for tests/sound_reference.py)
// A ROM that is not the known game exits with code 2 and writes nothing.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <random>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "audio_layer.hpp"
#include "battle_tables.hpp"
#include "growth_tables.hpp"
#include "hunt_tables.hpp"
#include "item_icons.hpp"
#include "json.hpp"
#include "known_rom.hpp"
#include "letter_tables.hpp"
#include "nitro_sprite.hpp"
#include "ntr/rom.hpp"
#include "qoa.hpp"
#include "shop_tables.hpp"
#include "species_table.hpp"
#include "upscale.hpp"

namespace {

namespace fs = std::filesystem;
using remake::rom::Rgba8Image;
using remake::rom::SpriteSet;

constexpr int kScaleHd = 4;
// common/e002_hunt_<set>: how each of the hunt's items looks on the field (docs/rom-facts.md, "Loja").
constexpr const char* kFieldSets[] = {
    "bom_flash", "bom_nomal", "bom_sleep",  "bom_stun",   "bullet_nomal", "bullet_sleep", "bullet_stun",
    "decoy",     "decoy2",    "digicach",   "digilight",  "digilight2",   "digiprison",   "hugemine",
    "niku_big",  "niku_nomal", "niku_poison", "niku_stun", "smallmine"};

std::vector<uint8_t> file_of(const ntr::Rom& rom, const std::string& path) {
    const std::optional<ntr::NitroFile> f = rom.find_file(path);
    if (!f) throw std::runtime_error("not in the ROM: " + path);
    const std::span<const uint8_t> bytes = rom.fat_file(f->id);
    return {bytes.begin(), bytes.end()};
}

// <stem>.{nclr,ncer,nanr} and its characters: NCBR in digimon/'s main sets, NCGR in the sub ones.
SpriteSet load_set(const ntr::Rom& rom, const std::string& stem) {
    const std::string chars = rom.find_file(stem + ".ncbr") ? stem + ".ncbr" : stem + ".ncgr";
    return remake::rom::decode_sprite(file_of(rom, stem + ".nclr"), file_of(rom, chars), file_of(rom, stem + ".ncer"),
                                      file_of(rom, stem + ".nanr"));
}

// Writes `path` whole or not at all: `write` fills a file of its own beside it, which then takes its place. The game
// may be reading the cache meanwhile, or another run writing it.
template <class Write>
void replace_file(const fs::path& path, Write write) {
    static const std::string suffix = "." + std::to_string(std::random_device{}()) + ".tmp";
    const fs::path part = path.string() + suffix;
    try {
        write(part);
        fs::rename(part, path);
    } catch (...) {
        std::error_code ignored;
        fs::remove(part, ignored);
        throw;
    }
}

void write_text(const fs::path& path, const std::string& text) {
    replace_file(path, [&](const fs::path& part) {
        std::ofstream out(part, std::ios::binary);
        out << text;
        out.close();
        if (!out) throw std::runtime_error("cannot write " + path.string());
    });
}

// "" when there is none.
std::string read_text(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream s;
    s << in.rdbuf();
    return in ? s.str() : std::string();
}

void write_png(const fs::path& path, const Rgba8Image& image) {
    replace_file(path, [&](const fs::path& part) {
        std::string error;
        if (!remake::rom::write_png_rgba(part, image, error)) throw std::runtime_error(error);
    });
}

void blit(Rgba8Image& sheet, const Rgba8Image& image, int x, int y) {
    for (int row = 0; row < image.height; row++)
        std::copy_n(&image.rgba[size_t(row) * image.width * 4], size_t(image.width) * 4,
                    &sheet.rgba[(size_t(y + row) * sheet.width + x) * 4]);
}

// The cells of `set` in a grid (1 px apart), in 1x and, each cell enlarged on its own, in kScaleHd x.
void write_sprite(const SpriteSet& set, const fs::path& dir) {
    int cell_w = 1, cell_h = 1;
    for (const Rgba8Image& c : set.cells) {
        cell_w = std::max(cell_w, c.width);
        cell_h = std::max(cell_h, c.height);
    }
    const int count = int(set.cells.size());
    const int columns = std::max(1, int(std::ceil(std::sqrt(double(count)))));
    const int rows = std::max(1, (count + columns - 1) / columns);
    Rgba8Image sheet, hd;
    sheet.width = columns * (cell_w + 1);
    sheet.height = rows * (cell_h + 1);
    sheet.rgba.assign(size_t(sheet.width) * sheet.height * 4, 0);
    hd.width = sheet.width * kScaleHd;
    hd.height = sheet.height * kScaleHd;
    hd.rgba.assign(size_t(hd.width) * hd.height * 4, 0);

    std::ostringstream json;
    json << "{\n  \"scale_hd\": " << kScaleHd << ",\n  \"cells\": [";
    for (int i = 0; i < count; i++) {
        const Rgba8Image& c = set.cells[size_t(i)];
        const int x = (i % columns) * (cell_w + 1), y = (i / columns) * (cell_h + 1);
        blit(sheet, c, x, y);
        blit(hd, remake::rom::upscale_xbrz(c, kScaleHd), x * kScaleHd, y * kScaleHd);
        json << (i ? ",\n" : "\n") << "    {\"x\": " << x << ", \"y\": " << y << ", \"w\": " << c.width
             << ", \"h\": " << c.height << ", \"origin_x\": " << set.origins[size_t(i)][0]
             << ", \"origin_y\": " << set.origins[size_t(i)][1] << "}";
    }
    json << "\n  ],\n  \"animations\": [";
    for (size_t a = 0; a < set.animations.size(); a++) {
        json << (a ? ",\n" : "\n") << "    {\"frames\": [";
        const auto& frames = set.animations[a].frames;
        for (size_t f = 0; f < frames.size(); f++)
            json << (f ? ", " : "") << "{\"cell\": " << frames[f].cell << ", \"duration\": " << frames[f].duration_frames
                 << "}";
        json << "]}";
    }
    const remake::rom::BattleAnims b;
    json << "\n  ]";
    // An egg has two animations and no battle: "battle" is only there when each of its poses is.
    if (std::max({b.idle, b.walk, b.attack, b.special, b.hurt, b.down, b.win}) < set.animations.size())
        json << ",\n  \"battle\": {\"idle\": " << b.idle << ", \"walk\": " << b.walk << ", \"attack\": " << b.attack
         << ", \"special\": " << b.special << ", \"hurt\": " << b.hurt << ", \"down\": " << b.down
         << ", \"win\": " << b.win << "}";
    json << "\n}\n";

    fs::create_directories(dir);
    write_png(dir / "sheet.png", sheet);
    write_png(dir / "sheet_hd.png", hd);
    write_text(dir / "anim.json", json.str());
}

int extract(const ntr::Rom& rom, const fs::path& out, std::vector<std::string> bases) {
    const std::vector<remake::rom::SpeciesEntry> species = remake::rom::read_species(rom);
    fs::create_directories(out / "data");
    write_text(out / "data" / "species.json", remake::rom::base_layer_json(species));
    write_text(out / "data" / "evolutions.json",
               remake::rom::evolutions_layer_json(remake::rom::read_evolutions(rom), species));
    write_text(out / "data" / "facilities.json", remake::rom::facilities_layer_json(remake::rom::read_facilities(rom)));
    write_text(out / "data" / "rules.json", remake::rom::rules_layer_json(remake::rom::read_rules(rom, species)));
    write_text(out / "data" / "battle.json", remake::rom::battle_layer_json(remake::rom::read_battle_tables(rom)));
    write_text(out / "data" / "titles.json",
               remake::rom::titles_layer_json(remake::rom::read_titles(rom, species), species));
    write_text(out / "data" / "hunt.json", remake::rom::hunt_layer_json(remake::rom::read_gates(rom, species)));
    const std::vector<remake::rom::ShopRecord> shop = remake::rom::read_shop(rom);
    const std::string shop_text = remake::rom::shop_layer_json(shop);
    // written after the icons and the field: the same table is there only with them, which take longer than all the rest
    const bool kept = read_text(out / "data" / "shop.json") == shop_text;
    fs::create_directories(out / "icons");
    const std::vector<Rgba8Image> icons = remake::rom::read_item_icons(rom, shop);
    for (size_t i = 0; i < icons.size(); i++) {
        char name[16];
        std::snprintf(name, sizeof name, "%03u.png", shop[i].index);
        if (!kept || !fs::exists(out / "icons" / name))
            write_png(out / "icons" / name, remake::rom::upscale_xbrz(icons[i], kScaleHd));
    }
    for (const std::string set : kFieldSets)
        if (!kept || !fs::exists(out / "field" / set / "anim.json"))
            write_sprite(load_set(rom, "common/e002_hunt_" + set), out / "field" / set);
    write_text(out / "data" / "shop.json", shop_text);
    write_text(out / "data" / "letters.json",
               remake::rom::letters_layer_json(remake::rom::read_letters(rom, species), species));

    if (bases.empty()) {
        std::set<std::string> seen;
        for (const auto& e : species)
            if (seen.insert(e.sprite_base).second) bases.push_back(e.sprite_base);
    }
    for (const std::string& base : bases) write_sprite(load_set(rom, "digimon/" + base + "_main"), out / "sprites" / base);
    std::printf("%zu species, %zu sprite sets in %s\n", species.size(), bases.size(), out.c_str());
    return 0;
}

int cells(const ntr::Rom& rom, const std::string& base, const fs::path& dir) {
    fs::create_directories(dir);
    for (const char* side : {"main", "sub"}) {
        const SpriteSet set = load_set(rom, "digimon/" + base + "_" + side);
        for (size_t i = 0; i < set.cells.size(); i++) {
            char name[32];
            std::snprintf(name, sizeof name, "%s_%03zu.png", side, i);
            write_png(dir / name, set.cells[i]);
        }
        std::printf("%s %s: %zu cells, %zu animations\n", base.c_str(), side, set.cells.size(), set.animations.size());
    }
    return 0;
}

// The track `id` of an audio/ folder as a 16-bit WAV, its loop (when it has one) played a second time.
int wav(const fs::path& dir, const std::string& id, const fs::path& path) {
    const auto read = [](const fs::path& p) {
        std::ifstream in(p, std::ios::binary);
        if (!in) throw std::runtime_error("cannot read " + p.string());
        std::ostringstream s;
        s << in.rdbuf();
        return s.str();
    };
    namespace json = remake::core::json;
    const auto index = json::parse(read(dir / "index.json"));
    const json::Value* track = index && index->find("tracks") ? index->find("tracks")->find(id) : nullptr;
    if (!track) throw std::runtime_error("no track " + id);
    const std::string file = read(dir / (id + ".qoa"));
    std::vector<int16_t> samples =
        remake::rom::qoa_decode({reinterpret_cast<const uint8_t*>(file.data()), file.size()});
    const uint32_t channels = uint32_t(track->find("channels")->as_int()), rate = uint32_t(track->find("rate")->as_int());
    if (const json::Value* loop = track->find("loop")) {
        const size_t begin = size_t(loop->items().at(0).as_int()) * channels, end = size_t(loop->items().at(1).as_int()) * channels;
        const std::vector<int16_t> turn(samples.begin() + ptrdiff_t(begin), samples.begin() + ptrdiff_t(end));
        samples.resize(end);
        samples.insert(samples.end(), turn.begin(), turn.end());
    }
    std::ofstream out(path, std::ios::binary);
    const auto put = [&](uint32_t v, int bytes) {
        for (int i = 0; i < bytes; i++) out.put(char(v >> (8 * i)));
    };
    const uint32_t size = uint32_t(samples.size() * 2);
    out << "RIFF";
    put(36 + size, 4);
    out << "WAVEfmt ";
    put(16, 4);
    put(1, 2);
    put(channels, 2);
    put(rate, 4);
    put(rate * channels * 2, 4);
    put(channels * 2, 2);
    put(16, 2);
    out << "data";
    put(size, 4);
    for (int16_t v : samples) put(uint16_t(v), 2);
    out.close();
    if (!out) throw std::runtime_error("cannot write " + path.string());
    return 0;
}

int usage() {
    std::fprintf(stderr,
                 "usage: remake-extract <rom> <dir> [--species <sprite_base>...]\n"
                 "       remake-extract <rom> <dir> --audio\n"
                 "       remake-extract cells <rom> <sprite_base> <dir>\n"
                 "       remake-extract wav <audio folder> <ID> <file.wav>\n");
    return 64;
}

// Opens the ROM; nullopt (and the reason on stderr) when it is not the known game, or no DS ROM at all.
std::optional<ntr::Rom> open_known(const char* path) try {
    ntr::Rom rom = ntr::Rom::open(path);
    const ydie::RomCheck check = ydie::check_rom(rom);
    if (!check.ok()) {
        std::fprintf(stderr, "this ROM cannot be used: %s\n", check.message.c_str());
        return std::nullopt;
    }
    return rom;
} catch (const ntr::RomError& e) {
    std::fprintf(stderr, "remake-extract: %s\n", e.what());
    return std::nullopt;
}

}  // namespace

int main(int argc, char** argv) {
    if (argc < 3) return usage();
    try {
        if (std::string(argv[1]) == "cells") {
            if (argc != 5) return usage();
            const std::optional<ntr::Rom> rom = open_known(argv[2]);
            return rom ? cells(*rom, argv[3], argv[4]) : 2;
        }
        if (std::string(argv[1]) == "wav") return argc == 5 ? wav(argv[2], argv[3], argv[4]) : usage();
        if (argc == 4 && std::string(argv[3]) == "--audio") {
            const std::optional<ntr::Rom> rom = open_known(argv[1]);
            if (!rom) return 2;
            const fs::path out = fs::path(argv[2]) / "audio";
            std::printf("%zu tracks in %s\n", remake::rom::write_audio(*rom, out), out.c_str());
            return 0;
        }
        std::vector<std::string> bases;
        for (int i = 3; i < argc; i++) {
            if (std::string(argv[i]) != "--species") return usage();
            while (i + 1 < argc && argv[i + 1][0] != '-') bases.push_back(argv[++i]);
        }
        const std::optional<ntr::Rom> rom = open_known(argv[1]);
        return rom ? extract(*rom, argv[2], bases) : 2;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "remake-extract: %s\n", e.what());
        return 1;
    }
}
