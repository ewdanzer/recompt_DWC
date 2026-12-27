#include "audio_layer.hpp"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <fstream>
#include <functional>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "arm9_image.hpp"
#include "json.hpp"
#include "qoa.hpp"
#include "sequence_player.hpp"
#include "sound_data.hpp"

namespace remake::rom {
namespace {

namespace fs = std::filesystem;
namespace json = remake::core::json;

// ov019:0x02117728: the song of each arena, by its number in the archive.
constexpr int kArenaSongs[] = {9, 25, 11, 25, 26, 11, 4, 26, 10, 10, 12};
// arm9:0x020CB0F4: the song of each map of the hunt, map = 2 * gate + night (read by ov000:0x0211E394).
constexpr uint32_t kMaps = 0x020CB0F4, kMapSize = 0x58, kGates = 16;
// The move records (docs/rom-facts.md, "Golpes"): +0x60 the attacker's sound, +0x64 the hit's (there, "Som").
constexpr uint32_t kMoveTable = 0x020D13C4, kMoveSize = 0x68, kMoveCount = 596;
constexpr uint32_t kMoveCast = 0x60, kMoveHit = 0x64;
// ov019: the effect numbers those two choose from; 0 is no sound.
constexpr uint32_t kBattleOverlay = 19, kCastTable = 0x02137AF8, kHitTable = 0x02137A6C;

struct Track {
    std::string id;
    std::function<Rendered()> song;  // a song is played, anything else is copied
    std::vector<int16_t> samples;
    int rate = 0, channels = 1;
    std::optional<std::pair<uint32_t, uint32_t>> loop;
    size_t frames = 0;
};

void write_file(const fs::path& path, const void* data, size_t size) {
    std::ofstream out(path, std::ios::binary);
    out.write(static_cast<const char*>(data), std::streamsize(size));
    out.close();
    if (!out) throw std::runtime_error("cannot write " + path.string());
}

void write_track(Track& t, const fs::path& dir) {
    if (t.song) {
        Rendered r = t.song();
        t.samples = std::move(r.stereo);
        t.rate = kMusicRate;
        t.channels = 2;
        t.loop = r.loop;
    }
    t.frames = t.samples.size() / size_t(t.channels);
    const std::vector<uint8_t> file = qoa_encode(t.samples, t.channels, t.rate);
    write_file(dir / (t.id + ".qoa"), file.data(), file.size());
    t.samples = {};
}

// The tables of ov019, by RAM address.
std::string battle_effect(const ntr::Overlay& overlay, const SoundData& sounds, uint32_t table, uint32_t which) {
    if (which == 0) return "";
    const uint32_t at = table + 2 * which - overlay.entry.ram_addr;
    if (at + 2 > overlay.data.size()) throw std::runtime_error("sound: a move's effect outside its table");
    uint16_t number;
    std::memcpy(&number, overlay.data.data() + at, 2);
    const std::string name = sounds.effect_name(number);
    if (name.empty()) throw std::runtime_error("sound: a move with an unknown effect " + std::to_string(which));
    if (name.find("CMN_DUMMY") != std::string::npos) return "";  // the original's silence
    return name;
}

}  // namespace

static size_t write_all(const ntr::Rom& rom, const fs::path& dir);

size_t write_audio(const ntr::Rom& rom, const fs::path& dir) {
    try {
        return write_all(rom, dir);
    } catch (...) {
        // Most likely a full disk: give the space back, the farm's save needs it more. Only this folder's own files.
        std::error_code ignored;
        for (const fs::directory_entry& e : fs::directory_iterator(dir, ignored))
            if (e.path().extension() == ".qoa" || e.path().filename() == "index.tmp") fs::remove(e.path(), ignored);
        throw;
    }
}

static size_t write_all(const ntr::Rom& rom, const fs::path& dir) {
    const std::optional<ntr::NitroFile> archive = rom.find_file("sound_data.sdat");
    if (!archive) throw std::runtime_error("not in the ROM: sound_data.sdat");
    const SoundData sounds(rom.fat_file(archive->id));
    fs::create_directories(dir);
    fs::remove(dir / "index.json");  // from here to the end the folder is not whole

    std::vector<Track> tracks;
    const std::vector<std::string>& songs = sounds.sequence_names();
    // SoundData keeps the waves it decodes, without a lock: every song reads the archive with one of its own.
    for (size_t i = 0; i < songs.size(); i++) {
        if (songs[i].empty() || songs[i] == "SEQ_DUMMY") continue;
        Track t;
        t.id = songs[i];
        t.song = [&rom, id = archive->id, i] { return render_sequence(SoundData(rom.fat_file(id)), i); };
        tracks.push_back(std::move(t));
    }
    for (const auto& [name, number] : sounds.effects()) {
        Wave w = sounds.effect(name);
        Track t;
        t.id = name;
        t.rate = w.rate;
        if (w.loop) t.loop = std::pair(*w.loop, uint32_t(w.samples.size()));
        t.samples = std::move(w.samples);
        tracks.push_back(std::move(t));
    }
    for (size_t i = 0; i < sounds.stream_names().size(); i++) {
        if (sounds.stream_names()[i].empty()) continue;
        Stream s = sounds.stream(i);
        Track t;
        t.id = sounds.stream_names()[i];
        t.rate = s.rate;
        t.channels = s.channels;
        t.samples = std::move(s.samples);
        tracks.push_back(std::move(t));
    }

    std::atomic<size_t> next = 0;
    std::mutex lock;
    std::string error;
    {
        std::vector<std::jthread> workers;
        // Half of the machine: the game is already on screen.
        for (unsigned n = 0; n < std::clamp(std::thread::hardware_concurrency() / 2, 1u, 8u); n++)
            workers.emplace_back([&] {
                for (size_t i; (i = next++) < tracks.size();) {
                    try {
                        write_track(tracks[i], dir);
                    } catch (const std::exception& e) {
                        const std::lock_guard guard(lock);
                        error = tracks[i].id + ": " + e.what();
                        next = tracks.size();
                    }
                }
            });
    }
    if (!error.empty()) throw std::runtime_error(error);

    json::Value v = json::Value::object();
    v.set("schema", "audio");
    v.set("extractor", int64_t(kAudioExtractor));
    json::Value all = json::Value::object();
    for (const Track& t : tracks) {
        json::Value o = json::Value::object();
        o.set("file", t.id + ".qoa");
        o.set("rate", int64_t(t.rate));
        o.set("channels", int64_t(t.channels));
        o.set("frames", int64_t(t.frames));
        if (t.loop) {
            json::Value loop = json::Value::array();
            loop.push(int64_t(t.loop->first));
            loop.push(int64_t(t.loop->second));
            o.set("loop", loop);
        }
        all.set(t.id, o);
    }
    v.set("tracks", all);
    json::Value arenas = json::Value::array();
    for (int song : kArenaSongs) arenas.push(songs.at(size_t(song)));
    v.set("arenas", arenas);
    const Arm9Image image(rom.load_arm9());
    json::Value gates = json::Value::object();
    for (uint32_t g = 0; g < kGates; g++) gates.set("gate_" + std::to_string(g), songs.at(image.u32(kMaps + kMapSize * 2 * g)));
    v.set("gates", gates);
    const ntr::Overlay battle = rom.load_overlay9(kBattleOverlay);
    json::Value moves = json::Value::object();
    for (uint32_t r = 1; r < kMoveCount; r++) {
        const uint32_t a = kMoveTable + kMoveSize * r;
        const std::string cast = battle_effect(battle, sounds, kCastTable, image.u32(a + kMoveCast)),
                          hit = battle_effect(battle, sounds, kHitTable, image.u32(a + kMoveHit));
        if (cast.empty() && hit.empty()) continue;
        json::Value o = json::Value::object();
        if (!cast.empty()) o.set("cast", cast);
        if (!hit.empty()) o.set("hit", hit);
        moves.set(std::to_string(r), o);
    }
    v.set("moves", moves);
    const std::string text = json::write(v);
    write_file(dir / "index.tmp", text.data(), text.size());
    fs::rename(dir / "index.tmp", dir / "index.json");
    return tracks.size();
}

}  // namespace remake::rom
