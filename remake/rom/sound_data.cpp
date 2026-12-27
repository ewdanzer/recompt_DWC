#include "sound_data.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace remake::rom {
namespace {

enum Kind { kSequence, kArchive, kBank, kWaves, kStream = 7 };
constexpr int kStreamArchive = 0xFF;        // the archive number of an effect number that is a stream (arm9:0x0203DEB8)
constexpr size_t kBlockContent = 0x18;      // a file's one block, after both headers
constexpr size_t kMostSamples = 1 << 24;    // far above any wave of a 64 MB cartridge that is not broken

constexpr int kSteps[89] = {
    7,    8,    9,    10,   11,   12,   13,   14,   16,   17,   19,   21,   23,   25,    28,    31,    34,    37,
    41,   45,   50,   55,   60,   66,   73,   80,   88,   97,   107,  118,  130,  143,   157,   173,   190,   209,
    230,  253,  279,  307,  337,  371,  408,  449,  494,  544,  598,  658,  724,  796,   876,   963,   1060,  1166,
    1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428,  4871,  5358,  5894,  6484,
    7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
constexpr int kStepMoves[8] = {-1, -1, -1, -1, 2, 4, 6, 8};

[[noreturn]] void broken(const std::string& what) { throw std::runtime_error("sound archive: " + what); }

uint16_t half(std::span<const uint8_t> d, size_t at) { return uint16_t(d[at] | d[at + 1] << 8); }

std::vector<int16_t> decode_wave(std::span<const uint8_t> data, int format) {
    std::vector<int16_t> out;
    switch (format) {
        case 0:
            for (uint8_t b : data) out.push_back(int16_t(uint16_t(b) << 8));
            return out;
        case 1:
            for (size_t i = 0; i + 1 < data.size(); i += 2) out.push_back(int16_t(half(data, i)));
            return out;
        case 2: return data.size() < 4 ? out : decode_adpcm(data, (data.size() - 4) * 2);
        default: broken("a wave of an unknown format");
    }
}

}  // namespace

std::vector<int16_t> decode_adpcm(std::span<const uint8_t> data, size_t count) {
    if (data.size() < 4) broken("an ADPCM wave without its header");
    int value = int16_t(half(data, 0));
    int index = std::min(half(data, 2) & 0x7F, 88);
    count = std::min(count, (data.size() - 4) * 2);
    std::vector<int16_t> out;
    out.reserve(count);
    for (size_t i = 0; i < count; i++) {
        const int nibble = data[4 + i / 2] >> (i % 2 * 4) & 15, step = kSteps[index];
        int change = step >> 3;
        if (nibble & 1) change += step >> 2;
        if (nibble & 2) change += step >> 1;
        if (nibble & 4) change += step;
        value = nibble & 8 ? std::max(value - change, -0x7FFF) : std::min(value + change, 0x7FFF);
        index = std::clamp(index + kStepMoves[nibble & 7], 0, 88);
        out.push_back(int16_t(value));
    }
    return out;
}

uint32_t read_variable(std::span<const uint8_t> data, size_t& at) {
    uint32_t v = 0;
    for (;;) {
        if (at >= data.size()) broken("a sequence that runs past its end");
        const uint8_t b = data[at++];
        v = v << 7 | (b & 0x7F);
        if (!(b & 0x80)) return v;
    }
}

uint8_t SoundData::u8(size_t at) const {
    if (at >= bytes_.size()) broken("an offset outside the file");
    return bytes_[at];
}
uint16_t SoundData::u16(size_t at) const { return uint16_t(u8(at) | u8(at + 1) << 8); }
uint32_t SoundData::u32(size_t at) const { return u16(at) | uint32_t(u16(at + 2)) << 16; }

SoundData::SoundData(std::span<const uint8_t> bytes) : bytes_(bytes) {
    if (u32(0) != 0x54414453) broken("not an SDAT");
    symb_ = u32(0x10);  // 0: an archive without names
    info_ = u32(0x18);
    fat_ = u32(0x20);
    const auto names = [&](int kind) {
        std::vector<std::string> out(records(info_, kind).size());
        const std::vector<Record> found = symb_ ? records(symb_, kind) : std::vector<Record>{};
        for (size_t i = 0; i < std::min(out.size(), found.size()); i++)
            if (found[i].present) out[i] = name_at(found[i].offset, 0);
        return out;
    };
    sequences_ = names(kSequence);
    streams_ = names(kStream);
    if (!symb_) return;
    // A sequence archive's record is a pair: its name and the list of its effects' names.
    const size_t list = symb_ + u32(symb_ + 8 + 4 * kArchive);
    for (uint32_t a = 0, count = u32(list); a < count; a++) {
        const size_t sub = symb_ + u32(list + 4 + 8 * a + 4);
        for (uint32_t i = 0, n = u32(sub); i < n; i++) {
            const uint32_t offset = u32(sub + 4 + 4 * i);
            if (!offset) continue;
            const std::string name = name_at(symb_, offset);
            effects_.emplace(name, std::pair(int(a), int(i)));
            effect_numbers_.emplace(std::pair(int(a), int(i)), name);
        }
    }
}

std::vector<SoundData::Record> SoundData::records(size_t block, int kind) const {
    const uint32_t offset = u32(block + 8 + 4 * size_t(kind));
    if (!offset) return {};
    const uint32_t count = u32(block + offset);
    if (count > bytes_.size() / 4) broken("a list longer than the file");
    std::vector<Record> out(count);
    for (uint32_t i = 0; i < count; i++) {
        const uint32_t at = u32(block + offset + 4 + 4 * i);
        if (at) out[i] = {block + at, true};
    }
    return out;
}

std::string SoundData::name_at(size_t block, uint32_t offset) const {
    std::string s;
    for (size_t at = block + offset; const uint8_t c = u8(at); at++) s += char(c);
    return s;
}

std::span<const uint8_t> SoundData::file(uint32_t id) const {
    if (id >= u32(fat_ + 8)) broken("a file number that is not in it");
    const size_t offset = u32(fat_ + 12 + 16 * size_t(id)), size = u32(fat_ + 16 + 16 * size_t(id));
    if (offset > bytes_.size() || size > bytes_.size() - offset || size < kBlockContent) broken("a file outside it");
    return bytes_.subspan(offset, size);
}

SoundData::Record SoundData::record(int kind, size_t index, const char* what) const {
    const std::vector<Record> all = records(info_, kind);
    if (index >= all.size() || !all[index].present) broken(std::string("no ") + what + " " + std::to_string(index));
    return all[index];
}

std::string SoundData::effect_name(uint16_t number) const {
    const int archive = number >> 8, index = number & 0xFF;
    if (archive == kStreamArchive) return size_t(index) < streams_.size() ? streams_[size_t(index)] : "";
    const auto found = effect_numbers_.find({archive, index});
    return found == effect_numbers_.end() ? "" : found->second;
}

Sequence SoundData::sequence(size_t index) const {
    const Record r = record(kSequence, index, "sequence");
    const std::span<const uint8_t> f = file(u16(r.offset));
    const size_t base = size_t(f.data() - bytes_.data()), start = u32(base + kBlockContent);
    if (start >= f.size()) broken("a sequence without commands");
    return {f.subspan(start), u16(r.offset + 4), u8(r.offset + 6)};
}

Wave SoundData::effect(const std::string& name) const {
    const auto found = effects_.find(name);
    if (found == effects_.end()) broken("no effect " + name);
    const auto [archive, index] = found->second;
    const std::span<const uint8_t> f = file(u16(record(kArchive, size_t(archive), "sequence archive").offset));
    const size_t base = size_t(f.data() - bytes_.data()), entry = base + kBlockContent + 8 + 12 * size_t(index);
    if (uint32_t(index) >= u32(base + kBlockContent + 4)) broken("no effect " + name);
    size_t at = size_t(u32(base + kBlockContent)) + u32(entry);
    const int bank = u16(entry + 4);
    // `81 program`, then one note at full velocity, held to the wave's end.
    int program = 0;
    if (at < f.size() && f[at] == 0x81) program = int(read_variable(f, ++at));
    if (at + 2 >= f.size() || f[at] >= 0x80) broken(name + " is not one note");
    const int key = f[at];
    const std::optional<Instrument> tone = instrument(bank, program, key);
    if (!tone || tone->root != key) broken(name + " is not one wave as recorded");
    return *tone->wave;
}

const Wave& SoundData::wave(int archive, int index) const {
    const auto cached = waves_.find({archive, index});
    if (cached != waves_.end()) return cached->second;
    const std::span<const uint8_t> f = file(u32(record(kWaves, size_t(archive), "wave archive").offset) & 0xFFFFFF);
    const size_t base = size_t(f.data() - bytes_.data());
    if (f.size() < 0x3C || uint32_t(index) >= u32(base + 0x38)) broken("no wave " + std::to_string(index));
    const size_t head = u32(base + 0x3C + 4 * size_t(index));
    if (head > f.size() || f.size() - head < 12) broken("a wave outside its file");
    const size_t at = base + head;
    const int format = u8(at);
    const size_t loop_words = u16(at + 6), words = loop_words + size_t(u32(at + 8));
    if (words * 4 > f.size() - head - 12) broken("a wave longer than its file");
    Wave w;
    w.rate = u16(at + 2);
    if (w.rate == 0) broken("a wave without a rate");
    w.samples = decode_wave(f.subspan(head + 12, words * 4), format);
    if (u8(at + 1)) {
        const size_t start = format == 0 ? loop_words * 4 : format == 1 ? loop_words * 2 : (loop_words ? loop_words - 1 : 0) * 8;
        if (start < w.samples.size()) w.loop = uint32_t(start);
    }
    return waves_.emplace(std::pair(archive, index), std::move(w)).first->second;
}

std::optional<Instrument> SoundData::instrument(int bank, int program, int key) const {
    const Record r = record(kBank, size_t(bank), "bank");
    const std::span<const uint8_t> f = file(u32(r.offset));
    const size_t base = size_t(f.data() - bytes_.data());
    if (f.size() < 0x3C || program < 0 || uint32_t(program) >= u32(base + 0x38)) return std::nullopt;
    const uint32_t entry = u32(base + 0x3C + 4 * size_t(program));
    const int kind = entry & 0xFF;
    size_t at = base + (entry >> 8);
    if (kind == 16) {  // drums: one tone a key, each after its own kind
        const int low = u8(at), high = u8(at + 1);
        if (key < low || key > high) return std::nullopt;
        at += 2 + 12 * size_t(key - low);
    } else if (kind == 17) {  // a tone for every key up to its limit, 8 at most
        size_t region = 0;
        while (region < 8 && key > u8(at + region)) region++;
        if (region == 8) return std::nullopt;
        at += 8 + 12 * region;
    } else if (kind != 1) {
        return std::nullopt;
    }
    if (kind != 1) {
        if (u16(at) != 1) return std::nullopt;
        at += 2;
    }
    const int slot = u16(at + 2);
    if (slot > 3) broken("a tone of a fifth wave archive");
    Instrument t{&wave(u16(r.offset + 4 + 2 * size_t(slot)), u16(at)), u8(at + 4), u8(at + 5), u8(at + 6), u8(at + 7), u8(at + 8),
                 u8(at + 9)};
    return t;
}

Stream SoundData::stream(size_t index) const {
    const std::span<const uint8_t> f = file(u32(record(kStream, index, "stream").offset) & 0xFFFFFF);
    const size_t base = size_t(f.data() - bytes_.data()), h = base + kBlockContent;
    const int format = u8(h);
    Stream s;
    s.channels = u8(h + 2);
    s.rate = u16(h + 4);
    const size_t samples = u32(h + 0x0C), blocks = u32(h + 0x14), size = u32(h + 0x18), last_size = u32(h + 0x20),
                 last_count = u32(h + 0x24), count = u32(h + 0x1C);
    size_t at = u32(h + 0x10);
    if (s.channels < 1 || s.channels > 2 || s.rate == 0 || samples > kMostSamples || blocks > f.size()) broken("a stream's header");
    s.samples.reserve(samples * size_t(s.channels));
    for (size_t b = 0; b < blocks; b++) {
        const size_t bytes = b + 1 == blocks ? last_size : size, wanted = b + 1 == blocks ? last_count : count;
        std::vector<int16_t> channel[2];
        for (int c = 0; c < s.channels; c++) {
            if (at > f.size() || bytes > f.size() - at) broken("a stream longer than its file");
            channel[c] = decode_wave(f.subspan(at, bytes), format);
            if (channel[c].size() < wanted) broken("a stream's block shorter than it says");
            at += bytes;
        }
        for (size_t i = 0; i < wanted; i++)
            for (int c = 0; c < s.channels; c++) s.samples.push_back(channel[c][i]);
    }
    return s;
}

}  // namespace remake::rom
