// The battle's tables in the core (docs/desenho-remake-batalha.md, "Dados"): battle.json (the damage's tables, the
// action choice's, the moves and the SP) and titles.json (the titles, the free battle's models and bands, the rank's
// steps), both base layers from the player's ROM, over the species table.
#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "rng.hpp"
#include "species.hpp"

namespace remake::core {

enum class Strategy : uint8_t { Normal, Special, Support };
inline constexpr size_t kStrategies = 3;
enum class Element : uint8_t { None, Heat, Cold, Light, Darkness, Thunder };  // the move's +0x58
enum class MoveClass : uint8_t { Physical, Special, Support, None };           // +0x50
enum class Target : uint8_t { Foe, Self, Ally, Allies };                       // an SP's +0x54; Foe otherwise

struct Area {
    enum Kind : uint8_t { Single, Radius, All } kind = Single;
    int32_t radius = 0;  // fx32
};
struct SupportEffect {
    enum Kind : uint8_t { None, Heal, Revive, Buff, Provoke, Refresh } kind = None;
    int32_t amount = 0;  // HP for a heal, percent of the max HP for a revive
    uint32_t buff = 0, ticks = 0;
    bool all = false;
};
struct Move {
    std::string id, name;  // name: "" for a species' normal move (the original has none)
    uint32_t index = 0, kind = 0, power = 0, tp_cost = 0, status = 0;
    uint32_t slot = 0;  // a special's slot, 1 or 2; 0 otherwise
    MoveClass cls = MoveClass::Physical;
    Element element = Element::None;
    Target target = Target::Foe;
    std::optional<int32_t> range;  // fx32; the core's own reach when absent
    Area area;
    SupportEffect effect;
};

struct LevelRow {
    uint32_t attack = 0, ap = 0, defense = 0;
};
struct StrategyRow {                        // docs/rom-facts.md, "Escolha da ação"
    std::array<uint32_t, 6> weights{};      // of 103
    std::array<uint32_t, 8> tp_budget{};    // percent of the max TP, by phase
    std::array<uint32_t, 3> walk{};         // of 103
};
struct BattleTables {
    std::array<LevelRow, 27> levels{};
    std::array<uint32_t, 4> crit{};
    uint32_t fields = 0;                            // columns of field_by_type
    std::vector<std::vector<int32_t>> field_by_type;  // by species type
    std::array<uint32_t, 9> status_chance{}, status_chance_alt{};
    std::array<uint32_t, 15> status_ticks{};
    std::array<StrategyRow, kStrategies> strategies{};  // by Strategy
    std::array<std::optional<uint32_t>, 8> nature_rage{};  // by nature; none: never
};

struct TeamMember {
    std::string species;
    uint32_t hp = 0, tp = 0, attack = 0, defense = 0, wisdom = 0, speed = 0;
    std::array<int32_t, 5> ap{};  // heat cold thunder light darkness
    std::array<uint32_t, 2> sp{};
    Strategy strategy = Strategy::Normal;
    std::optional<uint32_t> nature;  // drawn when absent
};
struct Title {
    std::string id, name, rule;  // rule: the condition's text, "" without one
    uint32_t index = 0, group = 0, season = 0, day = 1, start_minute = 0, end_minute = 1440, team_size = 3,
             opponents = 3, min_stage = 0, max_stage = 6, field = 0, fee = 0, prize = 0, kind = 0, rounds = 1;
    std::vector<TeamMember> team;
};
// A team of an event round (docs/desenho-remake-campeonato.md, "Os eventos").
struct EventTeam {
    std::string name;
    std::vector<TeamMember> team;
};
// The qualifiers (index 0) or the championship (1): index is the original's +0xCE8.
struct EventData {
    std::string id, name, rule;
    uint32_t index = 0, prize = 0, field = 0, kind = 0, team_size = 3;
    std::vector<std::vector<EventTeam>> rounds;  // by round, the teams its opponent is drawn from
};
// A letter's battle (docs/desenho-remake-cartas.md): one team, its prize; index is the original's 101 to 151.
struct Challenge {
    std::string id, name, rule;
    uint32_t index = 0, prize = 0, kind = 0;
    std::vector<TeamMember> team;
};
struct FreeModel {
    std::string id, name;
    uint32_t index = 0, prize = 0, stars = 1;
    TeamMember member;
};
struct FreeBand {
    std::array<std::vector<std::string>, 4> seasons;  // model ids by season
    std::vector<std::string> general;
};
struct RankStep {  // rank r rises when `titles` titles of `group` are won
    uint32_t group = 0, titles = 0;
};
// The free battle's opponents of a day: singles, and teams of three.
struct FreeList {
    std::vector<std::string> singles;
    std::vector<std::array<std::string, 3>> triples;
    bool operator==(const FreeList&) const = default;
};

class BattleData {
public:
    // Both texts ("" and "" = no ROM yet: loaded() is false and nothing can be fought) over `species`. Checked: the
    // species' moves, the support moves, the team species (known, with battle data) and the bands' models resolve;
    // every by_type row has `fields` columns and every species type has a row; support[i].index is i; ids are
    // unique (titles, events and challenges together); a title's stages and minutes are in order; a rank step's group never goes
    // down; an event's team species are known and have battle data. nullopt and `error`
    // with the layer and the path ("titles: titles[4].team[0].species: unknown species ghostmon").
    static std::optional<BattleData> load(std::string_view battle, std::string_view titles,
                                          const SpeciesTable& species, std::string& error);

    bool loaded() const { return loaded_; }
    const BattleTables& tables() const { return tables_; }
    const Move* move(std::string_view id) const;
    const Move* support(uint32_t sp) const;  // nullptr for 0, for an SP without a move and past 29
    const std::string& support_name(uint32_t sp) const;  // "" past 29
    const std::vector<Title>& titles() const { return titles_; }
    const Title* title(std::string_view id) const;
    const std::vector<EventData>& events() const { return events_; }  // empty without "events" in the layer
    const EventData* event(std::string_view id) const;
    const Challenge* challenge(std::string_view id) const;  // nullptr without "challenges" in the layer
    const std::vector<FreeModel>& free_models() const { return models_; }
    const FreeModel* free_model(std::string_view id) const;
    const std::vector<FreeBand>& free_bands() const { return bands_; }
    uint32_t free_kind() const { return free_kind_; }
    uint32_t free_field() const { return free_field_; }
    uint32_t free_prize(const std::vector<std::string>& team) const;  // the models' prizes, summed
    // The day's list as arm9:0x0206820C draws it, with `rng` in its order: the even bands and up to half as many
    // drawn ones, sorted, one single from each (its season's models and the band's general ones, none twice); then
    // the same for the triples, whose first member is of the band and the other two of the next band (the one
    // before, at the last), drawn apart. A band without a candidate left gives nothing. No draw without data.
    FreeList draw_free_list(uint32_t season, Rng& rng) const;
    const std::vector<RankStep>& rank_steps() const { return steps_; }
    // The rank after a title won, as ov008:0x02114B48: one step up when the step of `rank` is met by the titles won
    // of its group (`won_by_group`), else `rank`.
    uint32_t next_rank(uint32_t rank, const std::array<uint32_t, 5>& won_by_group) const;
    const SpeciesTable& species() const { return species_; }

private:
    SpeciesTable species_;
    bool loaded_ = false;
    BattleTables tables_;
    std::vector<Move> moves_;
    std::map<std::string, size_t, std::less<>> move_at_;
    std::array<std::optional<size_t>, 30> support_move_{};
    std::array<std::string, 30> support_names_{};
    std::vector<Title> titles_;
    std::map<std::string, size_t, std::less<>> title_at_;
    std::vector<EventData> events_;
    std::map<std::string, size_t, std::less<>> event_at_;
    std::map<std::string, Challenge, std::less<>> challenges_;
    std::vector<FreeModel> models_;
    std::map<std::string, size_t, std::less<>> model_at_;
    std::vector<FreeBand> bands_;
    uint32_t free_kind_ = 0, free_field_ = 0;
    std::vector<RankStep> steps_;
};

}  // namespace remake::core
