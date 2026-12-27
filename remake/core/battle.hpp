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
#include <string_view>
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
    // the status it comes in with, 0 none (a wild one put to sleep in the hunt: docs/desenho-remake-loja.md, "Na luta")
    uint32_t status = 0;
    uint32_t boost = 0;  // +0x4C: it starts with buff 1 for 60 ticks each (ov019:0x0211BE98)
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
    int8_t order = -1;         // the OrderKind running (Strong pending, Retreat walking); -1 none
    int32_t focus = -1;        // the foe the Focus order points it at, while it holds
    uint32_t order_ticks = 0;  // what is left of the Focus or the Retreat
    std::string move;          // the move it is making while anim is Attack or Special; else empty
};
// The player's orders (docs/desenho-remake-ordens.md): invented, the original has none.
enum class OrderKind : uint8_t { Focus, Strong, Retreat, Cheer };
const char* order_name(OrderKind);  // focus, strong, retreat, cheer
std::optional<OrderKind> order_kind(std::string_view);
// An accepted order: given when the battle's ticks() was `tick`; target: Focus's foe, else -1.
struct Order {
    uint32_t tick = 0;
    OrderKind kind = OrderKind::Focus;
    uint32_t fighter = 0;
    int32_t target = -1;
    bool operator==(const Order&) const = default;
};
struct OrderAnswer {
    bool accepted = false, obeyed = false;  // obeyed: by at least one of the fighters it went to
    std::string refusal;                    // over, fighter, target, pending, no_special, meter; empty if accepted
    uint32_t cost = 0;                      // the order's price (an ignored one takes half)
    std::vector<std::pair<uint32_t, bool>> recipients;  // each fighter it went to and whether it obeyed, in order
};
enum class BattleEventKind : uint8_t { Hit, NoDamage, Support, Status, Fell, TimeUp, End, Order };
// actor and target are fighter indices (view() order); a status's damage has actor -1. Status: amount is the status.
// End: amount is the winning side. Order: actor the fighter it went to, target Focus's foe (or -1), move the order's
// name, amount 1 obeyed and 0 ignored; it comes first in the tick after the order was given.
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
    std::vector<FighterEnd> rival;   // side 1, in setup order (read by the practice battle: core/practice.hpp)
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
    uint32_t field() const { return field_; }  // the arena, 0 to 10
    uint32_t seconds_left() const;          // 120 down to 0, as the original's 120 − counter / 60
    std::vector<FighterView> view() const;  // side 0 first, in setup order
    BattleResult result() const;            // meaningful once over()
    void set_strategy(uint32_t fighter, Strategy);  // takes effect at the fighter's next choice

    // The orders: given between ticks to a standing fighter of side 0 (Focus goes to every standing one, at `target`).
    // Refused, nothing changes; accepted, each fighter it goes to obeys or ignores it by its nature and status, the
    // meter pays the cost (half if all ignore it) and the effect comes in the next tick.
    OrderAnswer order(OrderKind, uint32_t fighter, int32_t target = -1);
    std::string refusal(OrderKind, uint32_t fighter, int32_t target = -1) const;  // order()'s, without giving it
    uint32_t meter() const { return meter_; }
    static uint32_t cost(OrderKind);
    const std::vector<Order>& orders() const { return orders_; }  // the accepted ones, as given
    // Rever: the same setup with schedule(orders()) gives the same battle. Each order is given by order() at the start
    // of the tick() in which ticks() equals its tick, before the rest; one refused or out of order is reported on
    // stderr and dropped (a replay that went wrong).
    void schedule(std::vector<Order>);

private:
    friend struct BattleTestAccess;  // the tests' (test_orders.cpp)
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
        // the orders (invented: docs/desenho-remake-ordens.md)
        int32_t focus = -1;
        uint32_t focus_ticks = 0, retreat_ticks = 0;
        bool strong = false;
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
    bool obeys(const Fighter&, OrderKind);
    void fill_meter(const std::vector<BattleEvent>& events);
    uint32_t cooldown_of(const Fighter&, bool special) const;

    const BattleData* data_ = nullptr;
    std::vector<Fighter> fighters_;
    uint32_t field_ = 0;
    int32_t adjust_ = 100;
    uint64_t rng_state_ = 0;
    uint32_t ticks_ = 0;
    bool over_ = false, player_won_ = false, time_up_ = false;
    uint32_t meter_ = 0;
    uint64_t order_rng_ = 0;
    std::vector<Order> orders_;
    std::vector<BattleEvent> pending_;  // the orders' events (and the starting statuses'), for the next tick
    std::vector<Order> scheduled_;      // rever's orders, from next_scheduled_ on
    size_t next_scheduled_ = 0;
};

}  // namespace remake::core
