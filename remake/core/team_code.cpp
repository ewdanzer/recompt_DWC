#include "team_code.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>

#include "json.hpp"
#include "practice.hpp"
#include "titles.hpp"

namespace remake::core {
namespace {

constexpr std::string_view kHead = "DWC";
constexpr char kVersion = '1';  // one character: the body may follow without the '-'
constexpr std::string_view kDigits = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";  // Crockford's
constexpr size_t kGroup = 5, kIdTop = 64;
constexpr uint32_t kStatTop = 9999, kSpTop = 29, kNatures = 8;

void put(std::string& out, uint32_t v) {
    for (; v > 127; v >>= 7) out += char((v & 127) | 128);
    out += char(v);
}
uint32_t zigzag(int32_t v) { return v < 0 ? uint32_t(-v) * 2 - 1 : uint32_t(v) * 2; }

// Reads the bytes; past the end or over a bound, `ok` falls and stays so.
struct Reader {
    std::string_view bytes;
    bool ok = true;
    uint32_t number(uint32_t low, uint32_t high) {
        uint64_t v = 0;
        for (uint32_t shift = 0; ok; shift += 7) {
            if (bytes.empty() || shift > 28) break;
            const uint8_t b = uint8_t(bytes.front());
            bytes.remove_prefix(1);
            v |= uint64_t(b & 127) << shift;
            if (b & 128) continue;
            if (v < low || v > high) break;
            return uint32_t(v);
        }
        ok = false;
        return low;
    }
    std::string text(uint32_t top) {
        const uint32_t size = number(1, top);
        if (!ok || size > bytes.size()) return ok = false, "";
        const std::string out(bytes.substr(0, size));
        bytes.remove_prefix(size);
        return out;
    }
};

std::string crc_bytes(std::string_view s) {
    const uint32_t crc = json::crc32(s);
    std::string out;
    for (int k = 0; k < 4; k++) out += char((crc >> (8 * k)) & 255);
    return out;
}

std::optional<std::string> from_digits(std::string_view text) {
    std::string out;
    uint32_t bits = 0, held = 0;
    for (char c : text) {
        c = c == 'O' ? '0' : c == 'I' || c == 'L' ? '1' : c;
        const size_t v = kDigits.find(c);
        if (v == kDigits.npos) return std::nullopt;
        bits = (bits << 5) | uint32_t(v);
        held += 5;
        if (held < 8) continue;
        held -= 8;
        out += char((bits >> held) & 255);
        bits &= (1u << held) - 1;
    }
    if (held >= 5 || bits) return std::nullopt;  // the last digit's spare bits are 0
    return out;
}

}  // namespace

std::string write_team_code(const std::vector<Combatant>& team) {
    if (team.empty() || team.size() > kPracticeTeam) return "";
    std::string bytes;
    put(bytes, uint32_t(team.size()));
    for (const Combatant& c : team) {
        if (c.species.empty() || c.species.size() > kIdTop) return "";
        put(bytes, uint32_t(c.species.size()));
        bytes += c.species;
        put(bytes, std::clamp(c.max_hp, 1u, kStatTop));
        for (const uint32_t v : {c.max_tp, c.attack, c.defense, c.wisdom, c.speed}) put(bytes, std::min(v, kStatTop));
        for (const int32_t v : c.ap) put(bytes, zigzag(std::clamp(v, -int32_t(kStatTop), int32_t(kStatTop))));
        for (const uint32_t v : c.sp) put(bytes, v > kSpTop ? 0 : v);
        put(bytes, uint32_t(c.strategy));
        put(bytes, c.nature % kNatures);
    }
    bytes += crc_bytes(bytes);
    std::string out = std::string(kHead) + kVersion;
    uint32_t bits = 0, held = 0;
    size_t digits = 0;
    const auto digit = [&](uint32_t v) {
        if (digits++ % kGroup == 0) out += '-';
        out += kDigits[v & 31];
    };
    for (const char c : bytes) {
        bits = (bits << 8) | uint8_t(c);
        for (held += 8; held >= 5; held -= 5) digit(bits >> (held - 5));
        bits &= (1u << held) - 1;
    }
    if (held) digit(bits << (5 - held));
    return out;
}

ReadTeam read_team_code(std::string_view text, const BattleData& data) {
    std::string code;
    for (const char c : text) {
        if (c == '-' || c == ' ' || (c >= '\t' && c <= '\r')) continue;
        code += c >= 'a' && c <= 'z' ? char(c - 'a' + 'A') : c;
        if (code.size() > kTeamCodeTop) break;
    }
    if (code.empty()) return {CodeRefusal::Empty, {}};
    if (!code.starts_with(kHead) || code.size() <= kHead.size()) return {CodeRefusal::NotACode, {}};
    const char version = code[kHead.size()];
    if (version < '1' || version > '9') return {CodeRefusal::NotACode, {}};
    if (version > kVersion) return {CodeRefusal::Newer, {}};
    const ReadTeam damaged{CodeRefusal::Damaged, {}};
    if (code.size() > kTeamCodeTop) return damaged;
    const std::optional<std::string> bytes = from_digits(std::string_view(code).substr(kHead.size() + 1));
    if (!bytes || bytes->size() < 5) return damaged;
    const std::string_view body = std::string_view(*bytes).substr(0, bytes->size() - 4);
    if (crc_bytes(body) != bytes->substr(body.size())) return damaged;
    Reader in{body};
    ReadTeam out;
    bool known = true;
    for (uint32_t left = in.number(1, kPracticeTeam); left > 0 && in.ok; left--) {
        Combatant c;
        c.species = in.text(kIdTop);
        c.hp = c.max_hp = in.number(1, kStatTop);
        c.tp = c.max_tp = in.number(0, kStatTop);
        for (uint32_t* v : {&c.attack, &c.defense, &c.wisdom, &c.speed}) *v = in.number(0, kStatTop);
        for (int32_t& v : c.ap) {
            const uint32_t z = in.number(0, kStatTop * 2);
            v = z & 1 ? -int32_t(z / 2) - 1 : int32_t(z / 2);
        }
        for (uint32_t& v : c.sp) v = in.number(0, kSpTop);
        c.strategy = Strategy(in.number(0, kStrategies - 1));
        c.nature = in.number(0, kNatures - 1);
        const Species* s = data.species().find(data.species().resolve(c.species));
        if (s) c.species = s->id;
        known = known && s && s->battle && s->stage >= kFirstBattleStage;
        out.team.push_back(c);
    }
    if (!in.ok || !in.bytes.empty()) return damaged;
    if (!known) return {CodeRefusal::UnknownSpecies, {}};
    return out;
}

}  // namespace remake::core
