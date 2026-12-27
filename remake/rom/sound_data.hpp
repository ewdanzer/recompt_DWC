// The sound archive of a Nitro game (SDAT; docs/rom-facts.md, "Som"): its sequences, the banks and waves they play, the
// one-wave effects of its sequence archives and its streams. Layouts as GBATEK and the NitroSystem write them.
// A malformed archive throws std::runtime_error; nothing is read outside `bytes`, which must outlive the object.
#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace remake::rom {

struct Wave {
    std::vector<int16_t> samples;
    int rate = 0;
    std::optional<uint32_t> loop;  // the sample the wave goes back to at its end; none: it plays once
};

struct Instrument {
    const Wave* wave = nullptr;
    int root = 60, attack = 127, decay = 127, sustain = 127, release = 127, pan = 64;
};

struct Sequence {
    std::span<const uint8_t> commands;
    int bank = 0, volume = 127;
};

struct Stream {
    int rate = 0, channels = 1;
    std::vector<int16_t> samples;  // interleaved
};

class SoundData {
public:
    explicit SoundData(std::span<const uint8_t> bytes);

    // Names as the archive writes them ("" for an unnamed or missing one), by number.
    const std::vector<std::string>& sequence_names() const { return sequences_; }
    const std::vector<std::string>& stream_names() const { return streams_; }
    // The effects of every sequence archive: name -> (archive, number).
    const std::map<std::string, std::pair<int, int>>& effects() const { return effects_; }
    // The name of an effect number of the game, archive << 8 | number, with 0xFF as the streams' archive; "" for none.
    std::string effect_name(uint16_t number) const;

    Sequence sequence(size_t index) const;
    // The one wave an effect plays, as recorded: throws when the effect is anything but one note at the wave's root.
    Wave effect(const std::string& name) const;
    Stream stream(size_t index) const;
    // What `program` of `bank` plays for `key`; none for an empty instrument or one that is not a wave.
    std::optional<Instrument> instrument(int bank, int program, int key) const;

private:
    struct Record {
        size_t offset = 0;
        bool present = false;
    };
    uint8_t u8(size_t at) const;
    uint16_t u16(size_t at) const;
    uint32_t u32(size_t at) const;
    std::vector<Record> records(size_t block, int kind) const;
    std::string name_at(size_t block, uint32_t offset) const;
    std::span<const uint8_t> file(uint32_t id) const;
    Record record(int kind, size_t index, const char* what) const;
    const Wave& wave(int archive, int index) const;

    std::span<const uint8_t> bytes_;
    size_t symb_ = 0, info_ = 0, fat_ = 0;
    std::vector<std::string> sequences_, streams_;
    std::map<std::string, std::pair<int, int>> effects_;
    std::map<std::pair<int, int>, std::string> effect_numbers_;
    mutable std::map<std::pair<int, int>, Wave> waves_;  // (archive, index), decoded when first asked for
};

// `count` samples of 4-bit IMA-ADPCM, low nibble first, after the DS's 4-byte header (the first sample and step).
std::vector<int16_t> decode_adpcm(std::span<const uint8_t> data, size_t count);

// A number of the sequence format, 7 bits a byte, most significant first, at `at` (moved past it).
uint32_t read_variable(std::span<const uint8_t> data, size_t& at);

}  // namespace remake::rom
