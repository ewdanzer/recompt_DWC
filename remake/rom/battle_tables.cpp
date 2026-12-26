#include "battle_tables.hpp"

#include <cstring>
#include <stdexcept>

#include "arm9_image.hpp"
#include "game_text.hpp"
#include "json.hpp"
#include "letter_tables.hpp"
#include "species.hpp"

namespace remake::rom {

namespace {

namespace json = remake::core::json;

// docs/rom-facts.md, "Luta" and "Golpes": the tables the damage and the action choice read, by ov019's literals.
constexpr uint32_t kBattleOverlay = 19;
constexpr uint32_t kLevelsLiteral = 0x0211D134;  // -> the level table from +4 (arm9:0x020CA610), 16 bytes a row
constexpr uint32_t kLevelRows = 27;
constexpr uint32_t kFieldsLiteral = 0x0211D148;  // -> signed bytes, T[field + count * type]
constexpr uint32_t kFieldCount = 11, kSpeciesTypes = 8;
constexpr uint32_t kCritLiteral = 0x0211D14C;       // -> 4 int32
constexpr uint32_t kStatusLiteral = 0x0211D178;     // -> 9 int32, 8 bytes apart
constexpr uint32_t kStatusAltLiteral = 0x0211D174;  // the same for status 13
constexpr uint32_t kStatusTicks = 0x02137A0C;       // 15 u16, by status
constexpr uint32_t kStrategyRows = 0x02137AC8;      // 3 rows of 6 u16
constexpr uint32_t kTpBudget = 0x02137B34;          // 3 rows of 8 u16, percent
constexpr uint32_t kWalkRows = 0x021379C4;          // 3 rows of 3 u16
constexpr uint32_t kNatureRage = 0x021379B4;        // 8 u16; 9999 never
constexpr uint32_t kNever = 9999;

constexpr uint32_t kMoveTable = 0x020D13C4, kMoveSize = 0x68, kMoveCount = 596;
constexpr uint32_t kSupportCount = 30;     // SP 0 (none) .. 29; record 30 is the empty SP (class 3)
constexpr uint32_t kSupportText = 1276;    // ui/txt/txt_list_txt.dat
constexpr uint32_t kMoveNameText = 432;    // ui/txt/db_txt_list_txt.dat, counted as ov016:0x02116AF0 counts
constexpr uint32_t kFirstSpecies = 8;      // ov016:0x02116AF0 names the records of species past 7
// What ov019:0x0211C468 gives for the support effects 0xE..0x13 (docs/rom-facts.md, "Luta", step 2): code, not a table.
constexpr int32_t kHeal[6] = {300, 900, 2100, 200, 600, 1400};
constexpr uint32_t kHealFirst = 0x0E, kRefreshEffect = 0x14, kBuffFirst = 0x15;
constexpr uint32_t kBuffTicks = 900;                // ov019:0x0211C2A8, fighter +0x164
constexpr int32_t kReviveAlpha = 5, kReviveBeta = 30;  // ov019:0x0211B60C, percent of the max HP

// docs/rom-facts.md, "Títulos e campeonato".
constexpr uint32_t kTitleTable = 0x020CD608, kTitleSize = 0x28, kTitleCount = 62;
constexpr uint32_t kConditionTable = 0x020CCED8, kConditionSize = 0x28;
constexpr uint32_t kOpponents = 0x020EEE64, kOpponentSize = 0x14;
constexpr uint32_t kModelTable = 0x020E5564, kModelSize = 0x44;
constexpr uint32_t kEmptyModelSpecies = 228;
constexpr uint32_t kFreeFirst = 456, kFreeCount = 120, kFreeNameText = 1152;
// by band: four season lists and the general one, each a count (byte) and a pointer to int32 model indices
constexpr uint32_t kBands = 0x020C8F08, kBandSize = 0x14, kBandCount = 10;
constexpr uint32_t kRankTable = 0x020E3230, kRankSize = 0x24, kRankSteps = 7;  // ranks 0..6 rise by titles
constexpr uint32_t kStatTable = 0x020CA60C, kStatRows = 25;  // hp tp attack defense wisdom speed ap, u16
constexpr uint32_t kEntryStart = 420, kEntryEnd = 910;  // ov010:0x02119E14, literal ov010:0x0211A448
constexpr uint32_t kAnyStage = 7, kMinFightStage = 2, kMaxStage = 6;  // ov010:0x0211798C
constexpr uint32_t kFreeField = 2;  // the free battle of the slice (docs/rom-facts.md, "Luta")
// The events (docs/desenho-remake-campeonato.md, "Os eventos"): the records are pointed at by ov010's literal
// 0x02118A40; each is 0x10 bytes: +0x00 rounds (byte), +0x04 prize, +0x0C a list of 8 bytes per round (+0 the count of
// teams). The list's pointers are BSS copies that __sinit arm9:0x0209A058 makes of the opponent records 71 to 98, in
// the events' order (the qualifiers' rounds, then the championship's): the extractor reads the records.
constexpr uint32_t kEventRecords[2] = {0x020AA210, 0x020AA200};  // qualifiers, championship
constexpr uint32_t kEventRounds[2] = {3, 5};
constexpr uint32_t kFirstEventRecord = 71, kLastEventRecord = 98;
constexpr uint32_t kEventNameText = 799, kEventRuleText = 801;  // + the event's index
constexpr uint32_t kEventField = 10;  // ov010:0x02118B00 writes 10 to the battle setup's field (+0xFCBC) for kind 0

// The ARM9 static image and one overlay, by RAM address.
class Memory {
public:
    Memory(const ntr::Rom& rom, uint32_t overlay) : arm9_(rom.load_arm9()), overlay_(rom.load_overlay9(overlay)) {}
    const Arm9Image& arm9() const { return arm9_; }
    uint8_t u8(uint32_t a) const { return arm9_.contains(a) ? arm9_.u8(a) : *at(a, 1); }
    uint16_t u16(uint32_t a) const {
        if (arm9_.contains(a, 2)) return arm9_.u16(a);
        uint16_t v;
        std::memcpy(&v, at(a, 2), 2);
        return v;
    }
    uint32_t u32(uint32_t a) const {
        if (arm9_.contains(a, 4)) return arm9_.u32(a);
        uint32_t v;
        std::memcpy(&v, at(a, 4), 4);
        return v;
    }
    int32_t s32(uint32_t a) const { return int32_t(u32(a)); }

private:
    const uint8_t* at(uint32_t a, uint32_t size) const {
        const uint32_t base = overlay_.entry.ram_addr;
        if (a < base || uint64_t(a - base) + size > overlay_.data.size())
            throw std::runtime_error("battle: a read outside the ARM9 image and the overlay");
        return overlay_.data.data() + (a - base);
    }
    Arm9Image arm9_;
    ntr::Overlay overlay_;
};

const char* const kClasses[4] = {"physical", "special", "support", "none"};
const char* const kElements[6] = {"none", "heat", "cold", "light", "darkness", "thunder"};
const char* const kTargets[3] = {"self", "ally", "allies"};
const char* const kEffects[6] = {"", "heal", "revive", "buff", "provoke", "refresh"};
// The original's strategy index -> the remake's name (by the rows: 0 more specials, 1 more normals, 2 more SP).
const char* const kStrategyNames[3] = {"special", "normal", "support"};

// The SP's effect: by its category in ov019:0x0211B848 and, for heal, refresh and buff, by its +0x5C as the damage
// reads it.
void set_effect(MoveEntry& m) {
    const uint32_t sp = m.index;
    if (sp == 1) {
        m.effect = MoveEntry::Provoke;
    } else if (sp == 28 || sp == 29) {
        m.effect = MoveEntry::Revive;
        m.effect_amount = sp == 29 ? kReviveBeta : kReviveAlpha;
    } else if (m.status >= kHealFirst && m.status < kHealFirst + 6) {
        m.effect = MoveEntry::Heal;
        m.effect_amount = kHeal[m.status - kHealFirst];
        m.effect_all = m.target == 2;
    } else if (m.status == kRefreshEffect) {
        m.effect = MoveEntry::Refresh;
        m.effect_all = m.target == 2;
    } else if (m.status >= kBuffFirst && m.status < kBuffFirst + 9) {
        m.effect = MoveEntry::Buff;
        m.effect_buff = m.status - kBuffFirst + 1;
        m.effect_ticks = kBuffTicks;
        m.effect_all = m.target == 2;
    }
}

json::Value int_array(const auto& values) {
    json::Value a = json::Value::array();
    for (const auto v : values) a.push(int64_t(v));
    return a;
}

json::Value layer() {
    json::Value v = json::Value::object();
    v.set("layer", "base");
    v.set("format", int64_t(1));
    v.set("extractor", int64_t(kBaseLayerExtractor));
    return v;
}

uint32_t stat(const Arm9Image& image, uint32_t level, uint32_t column) {
    if (level >= kStatRows) throw std::runtime_error("titles: a model's level past the table");
    return image.u16(kStatTable + 16 * level + 2 * column);
}

Member member_of(const Arm9Image& image, uint32_t model, const std::vector<SpeciesEntry>& species) {
    const uint32_t m = kModelTable + kModelSize * model;
    Member out;
    out.species = image.u8(m);
    if (out.species >= species.size()) throw std::runtime_error("titles: a model of an unknown species");
    // arm9:0x020620E8: HP from the species' level, the rest from the model's levels
    out.hp = stat(image, species[out.species].stat_levels[0], 0);
    out.tp = stat(image, image.u32(m + 0x14), 1);
    out.attack = stat(image, image.u32(m + 0x18), 2);
    out.defense = stat(image, image.u32(m + 0x1C), 3);
    out.wisdom = stat(image, image.u32(m + 0x20), 4);
    out.speed = stat(image, image.u32(m + 0x24), 5);
    // the model's AP levels are in the record's order (heat cold darkness light thunder); ours: heat cold thunder
    // light darkness
    const uint32_t ap_offset[5] = {0x28, 0x2C, 0x38, 0x34, 0x30};
    for (uint32_t k = 0; k < 5; k++) out.ap[k] = stat(image, image.u32(m + ap_offset[k]), 6);
    for (uint32_t k = 0; k < 2; k++) {
        const uint32_t sp = image.u8(m + 0x3D + k);
        out.sp[k] = sp < kSupportCount ? sp : 0;  // 31: none
    }
    return out;
}

json::Value member_json(const Member& m, const std::vector<std::string>& ids) {
    json::Value v = json::Value::object();
    v.set("species", ids.at(m.species));
    v.set("hp", int64_t(m.hp));
    v.set("tp", int64_t(m.tp));
    v.set("attack", int64_t(m.attack));
    v.set("defense", int64_t(m.defense));
    v.set("wisdom", int64_t(m.wisdom));
    v.set("speed", int64_t(m.speed));
    json::Value ap = json::Value::object();
    const char* const names[5] = {"heat", "cold", "thunder", "light", "darkness"};
    for (uint32_t k = 0; k < 5; k++) ap.set(names[k], int64_t(m.ap[k]));
    v.set("ap", ap);
    v.set("strategy", "normal");  // the model has none (docs/rom-facts.md, "Títulos e campeonato")
    v.set("sp", int_array(m.sp));
    return v;
}

std::vector<uint32_t> model_list(const Arm9Image& image, uint32_t pointer) {
    const uint32_t count = image.u8(pointer), list = image.u32(pointer + 4);
    std::vector<uint32_t> out;
    for (uint32_t i = 0; i < count; i++) {
        const uint32_t model = image.u32(list + 4 * i);
        if (model < kFreeFirst || model >= kFreeFirst + kFreeCount) throw std::runtime_error("titles: a band's model");
        out.push_back(model);
    }
    return out;
}

}  // namespace

BattleTables read_battle_tables(const ntr::Rom& rom) {
    const Memory mem(rom, kBattleOverlay);
    BattleTables t;
    const uint32_t levels = mem.u32(kLevelsLiteral);
    for (uint32_t row = 0; row < kLevelRows; row++)
        t.levels.push_back({mem.u16(levels + 16 * row), mem.u16(levels + 16 * row + 4), mem.u16(levels + 16 * row + 8)});
    const uint32_t crit = mem.u32(kCritLiteral);
    for (uint32_t k = 0; k < 4; k++) t.crit[k] = mem.s32(crit + 4 * k);
    const uint32_t fields = mem.u32(kFieldsLiteral);
    t.field_count = kFieldCount;
    for (uint32_t type = 0; type < kSpeciesTypes; type++) {
        std::vector<int32_t> row;
        for (uint32_t f = 0; f < kFieldCount; f++) row.push_back(int8_t(mem.u8(fields + f + kFieldCount * type)));
        t.field_by_type.push_back(std::move(row));
    }
    const uint32_t status = mem.u32(kStatusLiteral), status_alt = mem.u32(kStatusAltLiteral);
    for (uint32_t k = 0; k < 9; k++) {
        t.status[k] = mem.u32(status + 8 * k);
        t.status_alt[k] = mem.u32(status_alt + 8 * k);
    }
    for (uint32_t k = 0; k < t.status_ticks.size(); k++) t.status_ticks[k] = mem.u16(kStatusTicks + 2 * k);
    for (uint32_t s = 0; s < 3; s++) {
        for (uint32_t k = 0; k < 6; k++) t.strategies[s].weights[k] = mem.u16(kStrategyRows + 12 * s + 2 * k);
        for (uint32_t k = 0; k < 8; k++) t.strategies[s].tp_budget[k] = mem.u16(kTpBudget + 16 * s + 2 * k);
        for (uint32_t k = 0; k < 3; k++) t.strategies[s].walk[k] = mem.u16(kWalkRows + 6 * s + 2 * k);
    }
    for (uint32_t n = 0; n < 8; n++) {
        const uint32_t v = mem.u16(kNatureRage + 2 * n);
        t.nature_rage[n] = v == kNever ? -1 : int32_t(v);
    }

    const std::vector<std::string> names = read_game_text(rom, "ui/txt/db_txt_list_txt.dat");
    const std::vector<std::string> text = read_game_text(rom, "ui/txt/txt_list_txt.dat");
    const Arm9Image& image = mem.arm9();
    uint32_t named = 0, previous = 0;
    for (uint32_t r = 1; r < kMoveCount; r++) {
        const uint32_t a = kMoveTable + kMoveSize * r;
        MoveEntry m;
        m.index = r;
        m.species = image.u32(a);
        m.slot = image.u32(a + 0x0C);
        m.kind = image.u32(a + 0x14);
        m.tp_cost = image.u16(a + 0x48);
        m.power = image.u16(a + 0x4A);
        m.cls = image.u32(a + 0x50);
        m.target = image.u32(a + 0x54);
        m.element = image.u32(a + 0x58);
        m.status = image.u32(a + 0x5C);
        if (m.cls > 3 || m.element > 5 || m.target > 2) throw std::runtime_error("battle: a move out of range");
        if (r < kSupportCount) {
            m.name = text.at(kSupportText + r);
            set_effect(m);
        } else if (r >= kSupportCount + 1 && m.species >= kFirstSpecies) {
            if (m.species == previous) m.name = names.at(kMoveNameText + named++);
            previous = m.species;
        }
        if (r == kSupportCount) continue;  // the empty SP
        t.moves.push_back(std::move(m));
    }
    for (uint32_t sp = 0; sp < kSupportCount; sp++) {
        t.support_names.push_back(sp == 0 ? text.at(kSupportText) : text.at(kSupportText + sp));
        const uint32_t cls = image.u32(kMoveTable + kMoveSize * sp + 0x50);
        t.support_move.push_back(sp > 0 && cls == 2 ? int32_t(sp) : -1);
    }
    // "None" is the name of SP 0; the test counts the 29 named SP after it
    return t;
}

TitleTables read_titles(const ntr::Rom& rom, const std::vector<SpeciesEntry>& species) {
    const Arm9Image image(rom.load_arm9());
    const std::vector<std::string> text = read_game_text(rom, "ui/txt/txt_list_txt.dat");
    TitleTables out;
    for (uint32_t n = 0; n < kTitleCount; n++) {
        const uint32_t a = kTitleTable + kTitleSize * n;
        TitleEntry e;
        e.index = n;
        e.name = text.at(image.u32(a + 0x00));
        e.group = image.u32(a + 0x10);
        e.season = image.u32(a + 0x14);
        e.day = image.u32(a + 0x18) + 1;
        e.field = image.u32(a + 0x1C);  // taken as the arena (task 3), not confirmed
        e.prize = image.u32(a + 0x20);
        e.fee = image.u32(a + 0x24);
        e.start_minute = kEntryStart;
        e.end_minute = kEntryEnd;
        if (const int32_t c = image.s32(a + 0x0C); c >= 0) {
            const uint32_t cond = kConditionTable + kConditionSize * uint32_t(c);
            e.team_size = image.u32(cond + 0x00);
            const uint32_t stage = image.u32(cond + 0x08);
            e.min_stage = stage == kAnyStage ? kMinFightStage : stage;
            e.max_stage = stage == kAnyStage ? kMaxStage : stage;
            e.rule = text.at(image.u32(cond + 0x20));
        }
        for (uint32_t k = 0; k < 3; k++) {
            const uint32_t model = image.u32(kOpponents + kOpponentSize * n + 4 * k);
            if (image.u8(kModelTable + kModelSize * model) == kEmptyModelSpecies) continue;
            e.team.push_back(member_of(image, model, species));
        }
        if (e.season > 3 || e.day > 8 || e.group > 4 || e.team_size < 1 || e.team_size > 3 || e.team.empty())
            throw std::runtime_error("titles: title " + std::to_string(n) + " out of range");
        out.titles.push_back(std::move(e));
    }
    uint32_t record = kFirstEventRecord;
    for (uint32_t index = 0; index < 2; index++) {
        const uint32_t a = kEventRecords[index];
        EventEntry e;
        e.index = index;
        e.name = text.at(kEventNameText + index);
        e.rule = text.at(kEventRuleText + index);
        e.prize = image.u32(a + 0x04);
        e.field = kEventField;
        const uint32_t rounds = image.u8(a + 0x00), list = image.u32(a + 0x0C);
        if (rounds != kEventRounds[index]) throw std::runtime_error("titles: an event's rounds out of range");
        for (uint32_t r = 0; r < rounds; r++) {
            std::vector<EventTeamEntry> teams;
            // ov010:0x02118518 draws the round's opponent among these
            for (uint32_t t = 0, count = image.u8(list + 8 * r); t < count; t++, record++) {
                if (record > kLastEventRecord) throw std::runtime_error("titles: an event's teams past record 98");
                const uint32_t o = kOpponents + kOpponentSize * record;
                EventTeamEntry team;
                team.record = record;
                team.name = text.at(image.u32(o + 0x0C));
                for (uint32_t k = 0; k < 3; k++) {
                    const uint32_t model = image.u32(o + 4 * k);
                    if (image.u8(kModelTable + kModelSize * model) == kEmptyModelSpecies) continue;
                    team.team.push_back(member_of(image, model, species));
                }
                teams.push_back(std::move(team));
            }
            e.rounds.push_back(std::move(teams));
        }
        out.events.push_back(std::move(e));
    }
    for (const Attachment& a : read_attachments(rom)) {  // each letter's battle, with the prize its attachment gives
        if (a.kind != Attachment::Battle) continue;
        const uint32_t o = kOpponents + kOpponentSize * uint32_t(a.value);
        ChallengeEntry c;
        c.index = uint32_t(a.value);
        c.prize = uint32_t(a.value2);
        c.name = one_line(text.at(image.u32(o + 0x0C)));
        c.rule = one_line(text.at(image.u32(o + 0x10)));
        for (uint32_t k = 0; k < 3; k++) {
            const uint32_t model = image.u32(o + 4 * k);
            if (image.u8(kModelTable + kModelSize * model) == kEmptyModelSpecies) continue;
            c.team.push_back(member_of(image, model, species));
        }
        out.challenges.push_back(std::move(c));
    }
    for (uint32_t k = 0; k < kFreeCount; k++) {
        const uint32_t model = kFreeFirst + k, m = kModelTable + kModelSize * model;
        FreeModel f;
        f.index = model;
        f.name = text.at(kFreeNameText + k);
        f.prize = image.u16(m + 0x0C);
        f.stars = image.u8(m + 0x43);
        f.member = member_of(image, model, species);
        out.models.push_back(std::move(f));
    }
    for (uint32_t band = 0; band < kBandCount; band++) {
        Band b;
        for (uint32_t s = 0; s < 4; s++) b.seasons[s] = model_list(image, image.u32(kBands + kBandSize * band + 4 * s));
        b.general = model_list(image, image.u32(kBands + kBandSize * band + 16));
        out.bands.push_back(std::move(b));
    }
    for (uint32_t r = 0; r < kRankSteps; r++) {
        const uint32_t row = kRankTable + kRankSize * r;
        out.rank_steps.emplace_back(image.u32(row + 4) - 1, image.u32(row + 0));
    }
    return out;
}

std::string battle_layer_json(const BattleTables& t) {
    json::Value v = layer();
    json::Value levels = json::Value::array();
    for (const auto& row : t.levels) {
        json::Value r = json::Value::object();
        r.set("attack", int64_t(row.attack));
        r.set("ap", int64_t(row.ap));
        r.set("defense", int64_t(row.defense));
        levels.push(r);
    }
    v.set("levels", levels);
    v.set("crit", int_array(t.crit));
    json::Value fields = json::Value::object();
    fields.set("count", int64_t(t.field_count));
    json::Value by_type = json::Value::array();
    for (const auto& row : t.field_by_type) by_type.push(int_array(row));
    fields.set("by_type", by_type);
    v.set("fields", fields);
    json::Value status = json::Value::object();
    status.set("normal", int_array(t.status));
    status.set("alt", int_array(t.status_alt));
    v.set("status_chance", status);
    v.set("status_ticks", int_array(t.status_ticks));
    json::Value strategies = json::Value::object();
    for (const uint32_t s : {1u, 0u, 2u}) {
        json::Value row = json::Value::object();
        row.set("weights", int_array(t.strategies[s].weights));
        row.set("tp_budget", int_array(t.strategies[s].tp_budget));
        row.set("walk", int_array(t.strategies[s].walk));
        strategies.set(kStrategyNames[s], row);
    }
    v.set("strategies", strategies);
    json::Value rage = json::Value::array();
    for (const int32_t r : t.nature_rage) rage.push(r < 0 ? json::Value() : json::Value(int64_t(r)));
    v.set("nature_rage", rage);
    json::Value moves = json::Value::array();
    for (const auto& m : t.moves) {
        json::Value o = json::Value::object();
        o.set("id", "move_" + std::to_string(m.index));
        o.set("index", int64_t(m.index));
        o.set("name", m.name);
        o.set("class", kClasses[m.cls]);
        o.set("element", kElements[m.element]);
        o.set("power", int64_t(m.power));
        o.set("tp_cost", int64_t(m.tp_cost));
        o.set("status", int64_t(m.status));
        o.set("kind", int64_t(m.kind));
        if (m.cls == 1 && (m.slot == 1 || m.slot == 2)) o.set("slot", int64_t(m.slot));
        if (m.index < kSupportCount) o.set("target", kTargets[m.target]);
        if (m.effect != MoveEntry::None) {
            json::Value e = json::Value::object();
            e.set("kind", kEffects[m.effect]);
            e.set("amount", int64_t(m.effect_amount));
            e.set("buff", int64_t(m.effect_buff));
            e.set("all", m.effect_all);
            e.set("ticks", int64_t(m.effect_ticks));
            o.set("effect", e);
        }
        moves.push(o);
    }
    v.set("moves", moves);
    json::Value support = json::Value::array();
    for (uint32_t sp = 0; sp < t.support_names.size(); sp++) {
        json::Value o = json::Value::object();
        o.set("index", int64_t(sp));
        o.set("name", t.support_names[sp]);
        o.set("move", t.support_move[sp] < 0 ? json::Value() : json::Value("move_" + std::to_string(t.support_move[sp])));
        support.push(o);
    }
    v.set("support", support);
    return json::write(v);
}

std::string titles_layer_json(const TitleTables& t, const std::vector<SpeciesEntry>& species) {
    std::vector<std::pair<std::string, uint32_t>> names;
    for (const auto& e : species) names.emplace_back(e.name, e.index);
    const std::vector<std::string> ids = core::base_ids(names);
    json::Value v = layer();
    json::Value titles = json::Value::array();
    for (const auto& e : t.titles) {
        json::Value o = json::Value::object();
        o.set("id", "title_" + std::to_string(e.index));
        o.set("index", int64_t(e.index));
        o.set("name", e.name);
        if (!e.rule.empty()) o.set("rule", e.rule);
        o.set("group", int64_t(e.group));
        o.set("season", int64_t(e.season));
        o.set("day", int64_t(e.day));
        o.set("start_minute", int64_t(e.start_minute));
        o.set("end_minute", int64_t(e.end_minute));
        o.set("team_size", int64_t(e.team_size));
        o.set("opponents", int64_t(e.team.size()));
        o.set("min_stage", int64_t(e.min_stage));
        o.set("max_stage", int64_t(e.max_stage));
        o.set("field", int64_t(e.field));
        o.set("fee", int64_t(e.fee));
        o.set("prize", int64_t(e.prize));
        o.set("kind", int64_t(1));
        json::Value team = json::Value::array();
        for (const auto& m : e.team) team.push(member_json(m, ids));
        o.set("team", team);
        titles.push(o);
    }
    v.set("titles", titles);
    json::Value events = json::Value::array();
    for (const auto& e : t.events) {
        json::Value o = json::Value::object();
        o.set("id", e.index == 0 ? "event_qualifiers" : "event_championship");
        o.set("index", int64_t(e.index));
        o.set("name", e.name);
        o.set("rule", e.rule);
        o.set("prize", int64_t(e.prize));
        o.set("field", int64_t(e.field));
        o.set("kind", int64_t(0));
        o.set("team_size", int64_t(3));  // ov010:0x02119950: up to three, as the titles
        json::Value rounds = json::Value::array();
        for (const auto& r : e.rounds) {
            json::Value teams = json::Value::array();
            for (const auto& team : r) {
                json::Value tm = json::Value::object();
                tm.set("name", team.name);
                json::Value members = json::Value::array();
                for (const auto& m : team.team) members.push(member_json(m, ids));
                tm.set("team", members);
                teams.push(tm);
            }
            json::Value round = json::Value::object();
            round.set("teams", teams);
            rounds.push(round);
        }
        o.set("rounds", rounds);
        events.push(o);
    }
    v.set("events", events);
    json::Value challenges = json::Value::array();
    for (const auto& e : t.challenges) {
        json::Value o = json::Value::object();
        o.set("id", "challenge_" + std::to_string(e.index));
        o.set("index", int64_t(e.index));
        o.set("name", e.name);
        o.set("rule", e.rule);
        o.set("prize", int64_t(e.prize));
        o.set("kind", int64_t(2));  // arm9:0x0208BB74: a free battle's
        json::Value team = json::Value::array();
        for (const auto& m : e.team) team.push(member_json(m, ids));
        o.set("team", team);
        challenges.push(o);
    }
    v.set("challenges", challenges);
    json::Value free = json::Value::object();
    free.set("kind", int64_t(2));
    free.set("field", int64_t(kFreeField));
    free.set("rotation", "draw");
    json::Value models = json::Value::array();
    for (const auto& f : t.models) {
        json::Value o = json::Value::object();
        o.set("id", "free_" + std::to_string(f.index));
        o.set("index", int64_t(f.index));
        o.set("name", f.name);
        o.set("prize", int64_t(f.prize));
        o.set("stars", int64_t(f.stars));
        o.set("member", member_json(f.member, ids));
        models.push(o);
    }
    free.set("models", models);
    const auto id_list = [](const std::vector<uint32_t>& list) {
        json::Value a = json::Value::array();
        for (const uint32_t m : list) a.push("free_" + std::to_string(m));
        return a;
    };
    json::Value bands = json::Value::array();
    for (const auto& b : t.bands) {
        json::Value o = json::Value::object();
        json::Value seasons = json::Value::array();
        for (const auto& s : b.seasons) seasons.push(id_list(s));
        o.set("seasons", seasons);
        o.set("general", id_list(b.general));
        bands.push(o);
    }
    free.set("bands", bands);
    v.set("free_battle", free);
    json::Value ranks = json::Value::object();
    json::Value steps = json::Value::array();
    for (const auto& [group, count] : t.rank_steps) {
        json::Value o = json::Value::object();
        o.set("group", int64_t(group));
        o.set("titles", int64_t(count));
        steps.push(o);
    }
    ranks.set("steps", steps);
    v.set("ranks", ranks);
    return json::write(v);
}

}  // namespace remake::rom
