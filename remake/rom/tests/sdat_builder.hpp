// Builds small sound archives (SDAT) with invented sounds, for the tests of the reader and of the sequence player.
#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace sdat {

using Bytes = std::vector<uint8_t>;

inline void put(Bytes& b, uint32_t v, int n) {
    for (int i = 0; i < n; i++) b.push_back(uint8_t(uint64_t(v) >> (8 * i)));
}
inline void set32(Bytes& b, size_t at, uint32_t v) {
    for (int i = 0; i < 4; i++) b[at + i] = uint8_t(v >> (8 * i));
}
inline void add(Bytes& b, const Bytes& more) { b.insert(b.end(), more.begin(), more.end()); }
inline void align(Bytes& b) {
    while (b.size() % 4) b.push_back(0);
}

// A nitro file with one block: `head` is the 16 + 8 bytes before the block's content.
inline Bytes file(const char* magic, const Bytes& body) {
    Bytes b;
    for (int i = 0; i < 4; i++) b.push_back(uint8_t(magic[i]));
    put(b, 0x0100FEFF, 4);
    put(b, uint32_t(body.size() + 0x18), 4);
    put(b, 0x10, 2);
    put(b, 1, 2);
    for (char c : std::string("DATA")) b.push_back(uint8_t(c));
    put(b, uint32_t(body.size() + 8), 4);
    add(b, body);
    return b;
}

struct WaveSpec {
    int format = 1;  // 0 PCM8, 1 PCM16, 2 ADPCM
    int rate = 16384;
    Bytes data;           // a multiple of 4 bytes
    int loop_words = -1;  // where the loop starts, in words of the data; -1: no loop
};

inline WaveSpec pcm16(const std::vector<int16_t>& samples, int rate, int loop_sample = -1) {
    WaveSpec w;
    w.rate = rate;
    for (int16_t s : samples) put(w.data, uint16_t(s), 2);
    align(w.data);
    w.loop_words = loop_sample < 0 ? -1 : loop_sample / 2;
    return w;
}

inline Bytes swar(const std::vector<WaveSpec>& waves) {
    Bytes body(32, 0);
    put(body, uint32_t(waves.size()), 4);
    const size_t table = body.size();
    body.resize(table + 4 * waves.size());
    for (size_t i = 0; i < waves.size(); i++) {
        const WaveSpec& w = waves[i];
        set32(body, table + 4 * i, uint32_t(body.size() + 0x18));
        const uint32_t words = uint32_t(w.data.size() / 4), loop = w.loop_words < 0 ? 0 : uint32_t(w.loop_words);
        put(body, uint32_t(w.format), 1);
        put(body, w.loop_words >= 0, 1);
        put(body, uint32_t(w.rate), 2);
        put(body, uint32_t(16756991 / w.rate), 2);
        put(body, loop, 2);
        put(body, words - loop, 4);
        add(body, w.data);
    }
    return file("SWAR", body);
}

struct Tone {
    int wave = 0, root = 60, attack = 127, decay = 127, sustain = 127, release = 127, pan = 64;
};
inline void put_tone(Bytes& b, const Tone& t) {
    put(b, uint32_t(t.wave), 2);
    put(b, 0, 2);
    for (int v : {t.root, t.attack, t.decay, t.sustain, t.release, t.pan}) put(b, uint32_t(v), 1);
}

struct InstrumentSpec {
    int kind = 1;  // 0 none, 1 wave, 2 PSG, 16 drums, 17 key split
    std::vector<Tone> tones;
    std::vector<int> keys;  // drums: {lowest, highest}; key split: the highest key of each tone
};

inline Bytes sbnk(const std::vector<InstrumentSpec>& instruments) {
    Bytes body(32, 0);
    put(body, uint32_t(instruments.size()), 4);
    const size_t table = body.size();
    body.resize(table + 4 * instruments.size());
    for (size_t i = 0; i < instruments.size(); i++) {
        const InstrumentSpec& s = instruments[i];
        set32(body, table + 4 * i, uint32_t(s.kind) | uint32_t(s.kind ? body.size() + 0x18 : 0) << 8);
        if (s.kind == 1 || s.kind == 2) put_tone(body, s.tones[0]);
        if (s.kind == 16) {
            put(body, uint32_t(s.keys[0]), 1);
            put(body, uint32_t(s.keys[1]), 1);
        }
        if (s.kind == 17)
            for (size_t k = 0; k < 8; k++) put(body, k < s.keys.size() ? uint32_t(s.keys[k]) : 0, 1);
        if (s.kind >= 16)
            for (const Tone& t : s.tones) {
                put(body, 1, 2);
                put_tone(body, t);
            }
        align(body);
    }
    return file("SBNK", body);
}

inline Bytes sseq(const Bytes& commands) {
    Bytes body;
    put(body, 0x1C, 4);
    add(body, commands);
    align(body);
    return file("SSEQ", body);
}

struct Archive {
    struct Seq {
        std::string name;
        Bytes commands;
        int volume = 127;
    };
    struct Effect {
        std::string name;
        Bytes commands;
    };
    struct Strm {
        std::string name;
        Bytes file;
    };
    std::vector<Seq> sequences;    // all on bank 0
    std::vector<Effect> effects;   // one sequence archive, on bank 0
    std::vector<Strm> streams;
    std::vector<InstrumentSpec> bank;
    std::vector<WaveSpec> waves;

    Bytes build() const {
        std::vector<Bytes> files;
        Bytes symb(0x40, 0), info(0x40, 0);
        const auto text = [&](const std::string& s) {
            const uint32_t at = uint32_t(symb.size());
            for (char c : s) symb.push_back(uint8_t(c));
            symb.push_back(0);
            return at;
        };
        // A block's record list of `kind`: `write` returns each record's offset.
        const auto list = [](Bytes& block, int kind, size_t count, size_t stride, const std::function<void(size_t, size_t)>& write) {
            align(block);
            const size_t at = block.size();
            set32(block, 8 + 4 * size_t(kind), uint32_t(at));
            put(block, uint32_t(count), 4);
            block.resize(block.size() + stride * count);
            for (size_t i = 0; i < count; i++) write(i, at + 4 + stride * i);
        };
        const auto record = [&](size_t slot, const Bytes& data) {
            align(info);
            set32(info, slot, uint32_t(info.size()));
            add(info, data);
        };
        list(symb, 0, sequences.size(), 4, [&](size_t i, size_t slot) { set32(symb, slot, text(sequences[i].name)); });
        list(info, 0, sequences.size(), 4, [&](size_t i, size_t slot) {
            Bytes r;
            put(r, uint32_t(files.size()), 4);
            put(r, 0, 2);
            put(r, uint32_t(sequences[i].volume), 1);
            put(r, 0x4040, 2);
            put(r, 0, 3);
            files.push_back(sseq(sequences[i].commands));
            record(slot, r);
        });
        if (!effects.empty()) {
            list(symb, 1, 1, 8, [&](size_t, size_t slot) {
                set32(symb, slot, text("ARCHIVE"));
                align(symb);
                const size_t at = symb.size();
                set32(symb, slot + 4, uint32_t(at));
                put(symb, uint32_t(effects.size()), 4);
                symb.resize(symb.size() + 4 * effects.size());
                for (size_t i = 0; i < effects.size(); i++) set32(symb, at + 4 + 4 * i, text(effects[i].name));
            });
            list(info, 1, 1, 4, [&](size_t, size_t slot) {
                Bytes body, commands;
                put(body, uint32_t(0x20 + 12 * effects.size()), 4);
                put(body, uint32_t(effects.size()), 4);
                for (const Effect& e : effects) {
                    put(body, uint32_t(commands.size()), 4);
                    put(body, 0, 2);
                    put(body, 127, 1);
                    put(body, 0, 5);
                    add(commands, e.commands);
                }
                add(body, commands);
                align(body);
                Bytes r;
                put(r, uint32_t(files.size()), 4);
                files.push_back(file("SSAR", body));
                record(slot, r);
            });
        }
        list(info, 2, 1, 4, [&](size_t, size_t slot) {
            Bytes r;
            put(r, uint32_t(files.size()), 4);
            put(r, 0, 2);
            put(r, 0xFFFFFFFF, 4);
            put(r, 0xFFFF, 2);
            files.push_back(sbnk(bank));
            record(slot, r);
        });
        list(info, 3, 1, 4, [&](size_t, size_t slot) {
            Bytes r;
            put(r, uint32_t(files.size()), 4);
            files.push_back(swar(waves));
            record(slot, r);
        });
        list(symb, 7, streams.size(), 4, [&](size_t i, size_t slot) { set32(symb, slot, text(streams[i].name)); });
        list(info, 7, streams.size(), 4, [&](size_t i, size_t slot) {
            Bytes r;
            put(r, uint32_t(files.size()), 4);
            put(r, 127, 4);
            files.push_back(streams[i].file);
            record(slot, r);
        });
        align(symb);
        align(info);
        Bytes out(0x40, 0), fat;
        for (int i = 0; i < 4; i++) out[size_t(i)] = uint8_t("SDAT"[i]);
        put(fat, 0x20544146, 4);
        put(fat, uint32_t(12 + 16 * files.size()), 4);
        put(fat, uint32_t(files.size()), 4);
        const size_t first = 0x40 + symb.size() + info.size() + 12 + 16 * files.size();
        size_t at = first;
        for (const Bytes& f : files) {
            put(fat, uint32_t(at), 4);
            put(fat, uint32_t(f.size()), 4);
            put(fat, 0, 8 - 4);
            put(fat, 0, 4);
            at += f.size() + 3 & ~size_t(3);
        }
        set32(out, 0x10, 0x40);
        set32(out, 0x14, uint32_t(symb.size()));
        set32(out, 0x18, uint32_t(0x40 + symb.size()));
        set32(out, 0x1C, uint32_t(info.size()));
        set32(out, 0x20, uint32_t(0x40 + symb.size() + info.size()));
        set32(out, 0x24, uint32_t(fat.size()));
        add(out, symb);
        add(out, info);
        add(out, fat);
        for (const Bytes& f : files) {
            add(out, f);
            align(out);
        }
        return out;
    }
};

// A stream of PCM16: `blocks` of each channel in turn.
inline Bytes strm16(int rate, int channels, const std::vector<std::vector<std::vector<int16_t>>>& blocks) {
    const uint32_t full = uint32_t(blocks[0][0].size()), last = uint32_t(blocks.back()[0].size());
    Bytes body;
    put(body, 1, 1);
    put(body, 0, 1);
    put(body, uint32_t(channels), 2);
    put(body, uint32_t(rate), 2);
    put(body, 0, 2);
    put(body, 0, 4);
    put(body, uint32_t(full * (blocks.size() - 1) + last), 4);
    put(body, 0x68, 4);
    put(body, uint32_t(blocks.size()), 4);
    for (uint32_t v : {full * 2, full, last * 2, last}) put(body, v, 4);
    body.resize(0x68 - 0x18);
    for (const auto& block : blocks)
        for (const auto& channel : block)
            for (int16_t s : channel) put(body, uint16_t(s), 2);
    return file("STRM", body);
}

}  // namespace sdat
