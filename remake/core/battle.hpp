// The battle (docs/desenho-remake-batalha.md, "Movimento, alvo e ritmo"): the original's numbers in the remake's own
// spatial simulation. Up to three against three on a flat arena, 60 ticks a second for 120 seconds; every hit is
// damage() (task 10), every choice follows ov019:0x0211D494 with the strategy tables, and every draw comes from the
// battle's own generator, so a seed gives one battle. The walking, reach, animations and target rule are the
// remake's (invented), with their numbers in battle.cpp's Pace, calibrated by task 15.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "battle_data.hpp"
#include "damage.hpp"
#include "growth_data.hpp"

namespace remake::core {

inline constexpr uint32_t kTicksPerSecond = 60, kBattleSeconds = 120;  // the counter's 120 (rom-facts "Tempo")
inline constexpr uint32_t kBattleTicks = kTicksPerSecond * kBattleSeconds;  // 7 200: past it, time is up

struct Combatant {
    std::string species;
    int32_t digimon = -1;  // index in Farm::digimon; -1 for an opponent
    uint32_t hp = 0, tp = 0, max_hp = 0, max_tp = 0, attack = 0, defense = 0, wisdom = 0, speed = 0;
    std::array<int32_t, 5> ap{};  // the farm's order: heat cold thunder light darkness
    std::array<uint32_t, 2> sp{};
    Strategy strategy = Strategy::Normal;
    uint32_t nature = 0;  // the record's +0x18: its rage threshold (nature_rage)
};
// start() takes the nine levels from the values (battle_levels); they are never stored.
struct BattleSetup {
    std::array<std::vector<Combatant>, 2> sides;  // 0: the player
    uint32_t field = 0, kind = 0;
    int32_t adjust = 100, round = -1;
    uint64_t seed = 0;
};
enum class Anim : uint8_t { Idle, Walk, Attack, Special, Hurt, Down, Win };
struct FighterView {
    uint32_t side = 0, slot = 0;
    std::string species;
    int32_t x = 0, y = 0;  // fx32 arena units
    int32_t hp = 0, tp = 0, max_hp = 0, max_tp = 0;
    Anim anim = Anim::Idle;
    bool down = false;
    uint32_t status = 0, buff = 0;
    Strategy strategy = Strategy::Normal;
};
enum class BattleEventKind : uint8_t { Hit, NoDamage, Support, Status, Fell, TimeUp, End };
// actor and target are fighter indices (view() order); a status's damage has actor -1. Status: amount is the status.
// End: amount is the winning side.
struct BattleEvent {
    BattleEventKind kind;
    uint32_t tick = 0;
    int32_t actor = -1, target = -1;
    std::string move{};
    int32_t amount = 0;
    bool critical = false;
    bool operator==(const BattleEvent&) const = default;
};
struct FighterEnd {
    int32_t digimon = -1;
    int32_t hp = 0, tp = 0;
    bool fell = false;
};
struct BattleResult {
    bool player_won = false, time_up = false;
    uint32_t ticks = 0;
    std::vector<FighterEnd> player;  // side 0, in setup order
};

class Battle {
public:
    // Refused (nullopt, `error`): a side with no fighter or more than 3, a fighter with no HP, a species unknown or
    // without `battle`, a move the data lacks, no battle data or no growth rules. The battle keeps pointers into
    // `data`: it must outlive the battle.
    static std::optional<Battle> start(const BattleSetup&, const BattleData& data, const Rules&, std::string& error);

    std::vector<BattleEvent> tick();        // 1/60 s; nothing once over()
    std::vector<BattleEvent> run_to_end();  // the same events as ticking one by one
    bool over() const { return over_; }
    uint32_t ticks() const { return ticks_; }
    uint32_t seconds_left() const;          // 120 down to 0, as the original's 120 − counter / 60
    std::vector<FighterView> view() const;  // side 0 first, in setup order
    BattleResult result() const;            // meaningful once over()
    void set_strategy(uint32_t fighter, Strategy);  // takes effect at the fighter's next choice

private:
    struct SpChoice {
        uint32_t category = 0;  // ov019:0x0211B848's: 1 heal, 2 heal all, 3 refresh, 4 refresh all, 5 buff an ally,
        const Move* move = nullptr;  // 6 own buff, all buff and provoke
    };
    enum class Plan : uint8_t { None, Attack, Support, Walk };
    struct Fighter {
        uint32_t side = 0, slot = 0;
        int32_t digimon = -1;
        std::string species;
        FighterState s;  // levels, buff (+0x160), buff2 = the status (+0x158), type, crit level, HP
        int32_t tp = 0, max_tp = 0;
        uint32_t nature = 0, scale = 1000;  // scale: the species' model scale in thousandths
        Strategy strategy = Strategy::Normal, next_strategy = Strategy::Normal;
        int32_t x = 0, y = 0;
        int32_t x0 = 0, y0 = 0;  // the place at the tick's start: the approach measures the reach from it
        std::vector<const Move*> normals;
        std::array<std::vector<const Move*>, 2> specials;  // by slot 1, 2
        std::vector<SpChoice> sps;
        uint32_t buff_ticks = 0, status_ticks = 0, status_clock = 0, provoke_ticks = 0, rage = 0;
        uint32_t wait = 0, anim_ticks = 0, hurt_ticks = 0, walk_left = 0;
        uint32_t cooldown = 0, impact_in = 0;  // +0x24; the ticks to the strike's impact (0: none pending)
        int32_t knock_x = 0, knock_y = 0;      // the hit's push, a tick
        Anim anim = Anim::Idle;
        bool moved = false, down = false, won = false, skip_next = false;
        bool decide = false;  // an action or a hold just ended: choose now, whatever the wait
        Plan plan = Plan::None;
        const Move* move = nullptr;
        int32_t target = -1, keep_at = 0;
    };

    void step(size_t i, std::vector<BattleEvent>& out);
    void choose(size_t i);
    void strike(size_t i);                                  // starts the strike; the impact comes later
    bool impact(size_t i, std::vector<BattleEvent>& out);  // true when the battle ended
    bool support(size_t i, std::vector<BattleEvent>& out);
    bool hit(size_t attacker, size_t victim, const Move&, std::vector<BattleEvent>& out);
    bool fall_check(size_t victim, std::vector<BattleEvent>& out);
    void set_status(size_t i, uint32_t status, std::vector<BattleEvent>& out);
    void finish_time_up(std::vector<BattleEvent>& out);
    void end(uint32_t winner, std::vector<BattleEvent>& out);
    int32_t nearest_foe(size_t i) const;
    bool standing(size_t i) const { return !fighters_[i].down; }
    uint32_t draw();
    uint32_t action_wait(const Fighter&) const;
    uint32_t cooldown_of(const Fighter&, bool special) const;

    const BattleData* data_ = nullptr;
    std::vector<Fighter> fighters_;
    uint32_t field_ = 0;
    int32_t adjust_ = 100;
    uint64_t rng_state_ = 0;
    uint32_t ticks_ = 0;
    bool over_ = false, player_won_ = false, time_up_ = false;
};

}  // namespace remake::core
