#include "game_text.hpp"

#include <stdexcept>

namespace remake::rom {

namespace {

constexpr std::string_view kHeader = "utf-16<>\n";
constexpr std::string_view kSeparator = "<>\n";
constexpr std::string_view kEnd = "<END>\n";

void append_utf8(std::string& out, uint32_t c) {
    if (c < 0x80) {
        out.push_back(char(c));
    } else if (c < 0x800) {
        out.push_back(char(0xC0 | (c >> 6)));
        out.push_back(char(0x80 | (c & 0x3F)));
    } else if (c < 0x10000) {
        out.push_back(char(0xE0 | (c >> 12)));
        out.push_back(char(0x80 | ((c >> 6) & 0x3F)));
        out.push_back(char(0x80 | (c & 0x3F)));
    } else {
        out.push_back(char(0xF0 | (c >> 18)));
        out.push_back(char(0x80 | ((c >> 12) & 0x3F)));
        out.push_back(char(0x80 | ((c >> 6) & 0x3F)));
        out.push_back(char(0x80 | (c & 0x3F)));
    }
}

bool at(const std::vector<uint8_t>& bytes, size_t pos, std::string_view text) {
    return pos + text.size() <= bytes.size() &&
           std::equal(text.begin(), text.end(), bytes.begin() + std::ptrdiff_t(pos),
                      [](char a, uint8_t b) { return uint8_t(a) == b; });
}

}  // namespace

std::vector<std::string> decode_game_text(const std::vector<uint8_t>& bytes) {
    if (!at(bytes, 0, kHeader)) throw std::runtime_error("game text: no utf-16 header");
    size_t pos = kHeader.size();
    size_t count = 0, digits = 0;
    for (; pos < bytes.size() && bytes[pos] >= '0' && bytes[pos] <= '9' && digits < 6; pos++, digits++)
        count = count * 10 + (bytes[pos] - '0');
    if (digits == 0 || !at(bytes, pos, kSeparator)) throw std::runtime_error("game text: no count");
    pos += kSeparator.size();
    std::vector<std::string> out;
    // Each entry is UTF-16LE code units up to the ASCII separator; the separators keep the code units unaligned to
    // the file, so the scan goes by code unit from where the entry starts.
    while (out.size() < count) {
        std::string s;
        for (;;) {
            if (at(bytes, pos, kSeparator)) break;
            if (pos + 2 > bytes.size()) throw std::runtime_error("game text: an entry runs past the end");
            uint32_t c = uint32_t(bytes[pos]) | uint32_t(bytes[pos + 1]) << 8;
            pos += 2;
            if (c >= 0xD800 && c < 0xDC00 && pos + 2 <= bytes.size()) {
                const uint32_t low = uint32_t(bytes[pos]) | uint32_t(bytes[pos + 1]) << 8;
                if (low >= 0xDC00 && low < 0xE000) {
                    c = 0x10000 + ((c - 0xD800) << 10) + (low - 0xDC00);
                    pos += 2;
                }
            }
            append_utf8(s, c);
        }
        pos += kSeparator.size();
        out.push_back(std::move(s));
    }
    if (!at(bytes, pos, kEnd)) throw std::runtime_error("game text: no <END> after the entries");
    return out;
}

std::vector<std::string> read_game_text(const ntr::Rom& rom, std::string_view path) {
    const std::optional<ntr::NitroFile> f = rom.find_file(path);
    if (!f) throw std::runtime_error("not in the ROM: " + std::string(path));
    const std::span<const uint8_t> bytes = rom.fat_file(f->id);
    return decode_game_text({bytes.begin(), bytes.end()});
}

}  // namespace remake::rom
