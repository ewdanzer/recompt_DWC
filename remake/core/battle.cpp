#include "battle.hpp"

#include <algorithm>
#include <cstdio>

#include "orders.hpp"

namespace remake::core {

namespace {

// docs/desenho-remake-batalha.md, "Movimento, alvo e ritmo": the remake's arena, speeds, reaches and animation
// lengths. Calibrated by task 15 on the port's fighters, read frame by frame (docs/rom-facts.md, "Ritmo da luta"):
// a unit is 16 of the original's pixels (the two sides start 192 apart, here 12 units), the approach is the same at
// every speed level, a normal lands 16 frames into its 53, a special 1 frame into about 14, a hit holds the victim 29
// frames (13 after a special) and pushes it about 54 pixels (20 after a special). The area's slack, the support's
// length and the taunt are invented.
struct Pace {
    static constexpr int32_t unit = 4096;  // fx32 1.0, 16 of the original's pixels
    static constexpr int32_t width = 16 * unit, height = 10 * unit;
    static constexpr std::array<int32_t, 2> start_x = {2 * unit, 14 * unit};
    // the formation (measured in one against three, docs/rom-facts.md "Ritmo da luta"): slot 0 in the middle, slots 1
    // and 2 16 pixels nearer the foe and 40 to each side; a lone fighter in the middle
    static constexpr int32_t mid_y = 5 * unit, flank_y = unit * 5 / 2, flank_ahead = unit;
    // the walk: the model's scale × 1.875 pixels a frame (+0x40 holds twice the scale, the walk is 15/16 of it;
    // measured 1.50, 1.70 and 1.875 at scales 0.8, 0.9 and 1.0), the same at any speed level
    static constexpr int32_t walk_per_scale = unit * 15 / 128;  // fx per tick at scale 1.0
    static constexpr int32_t reach = unit * 3 / 2, special_reach = 4 * unit;  // the strikes began 21 and 59 apart
    static constexpr int32_t slack = 3;  // the impact lands within reach × 3 / 2 of the target
    // the walk choice keeps one of the original's three distances, 50, 80 and 110 pixels (ov019:0x021379C4)
    static constexpr std::array<int32_t, 3> keep_at = {unit * 50 / 16, unit * 80 / 16, unit * 110 / 16};
    // a walk lasts whole steps of 15 to 28 ticks (the original's +0x170) until the wait is out: the choices while the
    // cooldown runs come every 80 or so ticks, not every wait
    static constexpr uint32_t step_min = 15, step_span = 14, opening = 0, min_wait = 20;
    static constexpr uint32_t attack_ticks = 53, special_ticks = 14, support_ticks = 36;
    static constexpr uint32_t impact_ticks = 16, special_impact_ticks = 1;
    static constexpr uint32_t hurt_ticks = 29, special_hurt_ticks = 13;
    static constexpr int32_t knock = unit * 54 / 16, special_knock = unit * 20 / 16;
    static constexpr uint32_t provoke_ticks = 900;  // the taunt lasts as the buffs (the data gives it no length)
};

// The original's rules (docs/rom-facts.md, "Golpes" and "Escolha da ação").
constexpr uint32_t kDraw = 103;           // channel 216 draws 0..102
constexpr uint32_t kMaxHp = 999999;       // the core's own bound (the farm's is 9999), so the time-up sums stay exact
constexpr uint32_t kPhaseTicks = 900;     // the TP budget's phase: min(counter / 900, 7)
constexpr uint32_t kBuffTicks = 900;      // ov019:0x0211C2A8
constexpr uint32_t kWaitBase = 90, kWaitPerLevel = 2;  // the wait from a choice: 90 − 2 × the wisdom level
// the cooldown +0x24 from a strike's start, measured (rom-facts "Ritmo da luta"): 150 − 5/4 × the speed level, 40 more
// for a special; a move is chosen only once it is out (ov019:0x0211D494)
constexpr uint32_t kCooldownBase = 150, kCooldownSpecial = 40;
constexpr uint32_t kProteinBuff = 1, kProteinTicks = 60;  // ov019:0x0211BE98: for each protein eaten
constexpr uint32_t kSpeedBuff = 3;        // × 0.8 on the wait, × 1.25 on the walk
// The fighter's status a move's +0x5C puts (ov019:0x0211C468's last switch).
constexpr std::array<uint32_t, 14> kStatusOfMove = {0, 5, 7, 10, 9, 11, 8, 6, 12, 13, 2, 1, 4, 14};
constexpr uint32_t kFear = 2, kRage = 1;
constexpr uint32_t kRagePhysical = 1, kRageSpecial = 10, kRageStatus = 10;  // the counter +0x22

bool walks_only(uint32_t status) { return status == kFear || status == 5; }  // invented for b1: the fear row and
                                                                               // status 5's walk are not extracted
bool loses_turn(uint32_t status) { return status == 3 || status == 4; }      // the next action is an animation
bool ends_at_choice(uint32_t status) { return status == 8 || status == 9 || status == 10 || status == 12; }
bool slowed(uint32_t status) { return status == 6 || status == 13; }

int64_t isqrt(int64_t v) {
    if (v <= 0) return 0;
    int64_t r = 0, bit = int64_t(1) << 62;
    while (bit > v) bit >>= 2;
    while (bit) {
        if (v >= r + bit) {
            v -= r + bit;
            r = (r >> 1) + bit;
        } else {
            r >>= 1;
        }
        bit >>= 2;
    }
    return r;
}
int64_t dist2(int32_t ax, int32_t ay, int32_t bx, int32_t by) {
    const int64_t dx = int64_t(bx) - ax, dy = int64_t(by) - ay;
    return dx * dx + dy * dy;
}

int64_t reach_of(const Move& m) {
    return m.range ? *m.range : m.cls == MoveClass::Special ? Pace::special_reach : Pace::reach;
}

uint32_t sp_category(const Move& m) {
    switch (m.effect.kind) {
        case SupportEffect::Heal: return m.effect.all ? 2 : 1;
        case SupportEffect::Refresh: return m.effect.all ? 4 : 3;
        case SupportEffect::Buff: return (m.target == Target::Ally && !m.effect.all) ? 5 : 6;
        case SupportEffect::Provoke: return 6;
        case SupportEffect::Revive: return 7;
        default: return 0;
    }
}

}  // namespace

std::optional<Battle> Battle::start(const BattleSetup& setup, const BattleData& data, const Rules& rules,
                                    std::string& error) {
    if (!data.loaded()) {
        error = "no battle data";
        return std::nullopt;
    }
    if (!rules.loaded) {
        error = "no growth rules";
        return std::nullopt;
    }
    Battle b;
    b.data_ = &data;
    b.field_ = setup.field;
    b.adjust_ = setup.adjust;
    b.rng_state_ = setup.seed;
    b.meter_ = kMeterStart;
    b.order_rng_ = setup.seed ^ kOrderSeedSalt;
    for (uint32_t side = 0; side < 2; side++) {
        const auto& list = setup.sides[side];
        if (list.empty() || list.size() > 3) {
            error = "side " + std::to_string(side) + ": " + std::to_string(list.size()) + " fighters";
            return std::nullopt;
        }
        for (uint32_t slot = 0; slot < list.size(); slot++) {
            const Combatant& c = list[slot];
            const std::string where = "side " + std::to_string(side) + "[" + std::to_string(slot) + "]: ";
            const Species* sp = data.species().find(data.species().resolve(c.species));
            if (!sp || !sp->battle) {
                error = where + c.species + (sp ? " has no battle data" : " is unknown");
                return std::nullopt;
            }
            if (c.hp == 0 || c.max_hp == 0) {
                error = where + "no HP";
                return std::nullopt;
            }
            Fighter f;
            f.side = side;
            f.slot = slot;
            f.digimon = c.digimon;
            f.species = sp->id;
            f.s.levels = battle_levels(rules, c.attack, c.defense, c.wisdom, c.speed, c.ap);
            f.s.type = sp->battle->type;
            f.s.crit_level = sp->battle->crit_level;
            f.scale = sp->battle->scale;
            f.s.max_hp = int32_t(std::min(c.max_hp, kMaxHp));
            f.s.hp = int32_t(std::min(c.hp, uint32_t(f.s.max_hp)));
            f.max_tp = int32_t(std::min<uint32_t>(c.max_tp, INT32_MAX));
            f.tp = std::min(int32_t(std::min<uint32_t>(c.tp, INT32_MAX)), f.max_tp);
            f.nature = c.nature;
            f.strategy = f.next_strategy = c.strategy;
            // ov019:0x0211B848: the species' moves, up to three normal ones and three specials a slot
            for (const std::string& id : sp->battle->moves) {
                const Move* m = data.move(id);
                if (!m) {
                    error = where + c.species + ": unknown move " + id;
                    return std::nullopt;
                }
                if (m->cls == MoveClass::Physical && f.normals.size() < 3) f.normals.push_back(m);
                auto& slot_list = f.specials[m->slot == 2 ? 1 : 0];
                if (m->cls == MoveClass::Special && slot_list.size() < 3) slot_list.push_back(m);
            }
            // the record's two SP; one without a move has no effect and no cost (docs/desenho-remake-batalha.md)
            for (const uint32_t n : c.sp)
                if (const Move* m = data.support(n); m && sp_category(*m) != 0) f.sps.push_back({sp_category(*m), m});
            f.x = Pace::start_x[side] + (slot == 0 ? 0 : side == 0 ? Pace::flank_ahead : -Pace::flank_ahead);
            f.y = Pace::mid_y + (slot == 1 ? Pace::flank_y : slot == 2 ? -Pace::flank_y : 0);
            f.wait = Pace::opening;
            if (c.boost) f.s.buff = kProteinBuff, f.buff_ticks = c.boost * kProteinTicks;
            b.fighters_.push_back(std::move(f));
            if (c.status) b.set_status(b.fighters_.size() - 1, c.status, b.pending_);
        }
    }
    return b;
}

uint32_t Battle::draw() {
    Rng rng{rng_state_};
    return rng.below(kDraw);
}

uint32_t Battle::cooldown_of(const Fighter& f, bool special) const {
    const uint32_t less = f.s.levels[3] * 5 / 4;
    return (less < kCooldownBase ? kCooldownBase - less : 0) + (special ? kCooldownSpecial : 0);
}

uint32_t Battle::action_wait(const Fighter& f) const {
    const uint32_t less = kWaitPerLevel * f.s.levels[2];
    uint32_t w = less < kWaitBase ? kWaitBase - less : 0;
    if (f.s.buff == kSpeedBuff) w = w * 8 / 10;
    return std::max(w, Pace::min_wait);
}

int32_t Battle::nearest_foe(size_t i) const {
    // invented: the nearest standing foe (ties: the lower index); a foe whose taunt holds comes first
    const Fighter& f = fighters_[i];
    int32_t best = -1;
    bool best_taunts = false;
    int64_t best_d = 0;
    for (size_t k = 0; k < fighters_.size(); k++) {
        const Fighter& o = fighters_[k];
        if (o.side == f.side || o.down) continue;
        const bool taunts = o.provoke_ticks > 0;
        const int64_t d = dist2(f.x, f.y, o.x, o.y);
        if (best < 0 || (taunts && !best_taunts) || (taunts == best_taunts && d < best_d)) {
            best = int32_t(k);
            best_taunts = taunts;
            best_d = d;
        }
    }
    return best;
}

void Battle::choose(size_t i) {
    Fighter& f = fighters_[i];
    f.strategy = f.next_strategy;
    if (ends_at_choice(f.s.buff2)) f.s.buff2 = 0, f.status_ticks = 0;
    if (f.skip_next) {
        f.skip_next = false;
        if (loses_turn(f.s.buff2)) f.s.buff2 = 0, f.status_ticks = 0;
        f.wait = action_wait(f);
        return;
    }
    // the wait +0x28 runs from the choice (rom-facts "Ritmo da luta": set at every choice, counted down every frame)
    f.wait = action_wait(f);
    const BattleTables& t = data_->tables();
    const StrategyRow& row = t.strategies[size_t(f.strategy)];
    // ov019:0x0211D494: the TP it may spend is a share of the max by the strategy and the phase
    const uint32_t phase = std::min(ticks_ / kPhaseTicks, 7u);
    const int64_t budget = int64_t(f.max_tp) * row.tp_budget[phase] / 100;
    const int64_t avail = std::min<int64_t>(f.tp, budget);
    const auto attack = [&](const Move* m) {
        f.plan = Plan::Attack;
        f.move = m;
        f.target = f.focus >= 0 ? f.focus : nearest_foe(i);  // step() settles the taunt against the focus
    };
    // the orders, before the strategy (invented: docs/desenho-remake-ordens.md, "As ordens")
    if (f.retreat_ticks) {  // to the farthest distance until the retreat is over, no strike nor SP
        f.plan = Plan::Walk;
        f.keep_at = Pace::keep_at[2];
        f.walk_left = f.retreat_ticks;
        return;
    }
    if (f.strong && !walks_only(f.s.buff2)) {
        // the strongest attack special the whole TP pays, outside the strategy and its budget; a tie goes to slot 1
        const Move* best = nullptr;
        for (const auto& list : f.specials)
            for (const Move* m : list)
                if (int64_t(m->tp_cost) <= f.tp && (!best || m->power > best->power)) best = m;
        if (!best) {
            f.strong = false;  // no special fits any more: the order lapses
        } else if (f.cooldown) {
            f.wait = f.cooldown;  // stands until the cooldown is out, then chooses the special
            return;
        } else {
            return attack(best);  // strike() clears the mark when the special begins
        }
    }
    if (!walks_only(f.s.buff2) && f.cooldown == 0) {  // a move or an SP only once the cooldown is out
        const uint32_t r = draw();
        if (r < row.weights[2]) {
            for (size_t slot = 0; slot < 2; slot++) {
                if (r >= row.weights[slot] || f.specials[slot].empty()) continue;
                const Move* m = f.specials[slot][draw() % f.specials[slot].size()];
                if (int64_t(m->tp_cost) < avail) return attack(m);
            }
            if (!f.normals.empty()) return attack(f.normals[draw() % f.normals.size()]);
        } else if (r < row.weights[4]) {
            const auto sp_for = [&](uint32_t category) -> const Move* {
                for (const SpChoice& c : f.sps)
                    if (c.category == category && int64_t(c.move->tp_cost) < avail) return c.move;
                return nullptr;
            };
            const auto support = [&](const Move* m, int32_t target) {
                f.plan = Plan::Support;
                f.move = m;
                f.target = target;
            };
            // the allies, f included; "hurt" is the remake's at most half the HP (the original counts its own way)
            std::vector<size_t> allies;
            for (size_t k = 0; k < fighters_.size(); k++)
                if (fighters_[k].side == f.side && !fighters_[k].down) allies.push_back(k);
            const auto hurt = [&](size_t k) { return int64_t(fighters_[k].s.hp) * 2 <= fighters_[k].s.max_hp; };
            int32_t most_hurt = -1, with_status = -1;
            for (const size_t k : allies) {
                const int32_t missing = fighters_[k].s.max_hp - fighters_[k].s.hp;
                if (hurt(k) && (most_hurt < 0 || missing > fighters_[size_t(most_hurt)].s.max_hp -
                                                               fighters_[size_t(most_hurt)].s.hp))
                    most_hurt = int32_t(k);
                if (fighters_[k].s.buff2 != 0 && with_status < 0) with_status = int32_t(k);
            }
            if (const Move* m = sp_for(2); m && most_hurt >= 0) return support(m, int32_t(i));
            if (const Move* m = sp_for(1); m && most_hurt >= 0) return support(m, most_hurt);
            if (const Move* m = sp_for(4); m && with_status >= 0) return support(m, int32_t(i));
            if (const Move* m = sp_for(3); m && with_status >= 0) return support(m, with_status);
            if (const Move* m = sp_for(6)) {
                const bool useful = m->effect.kind == SupportEffect::Provoke ? f.provoke_ticks == 0
                                                                             : f.s.buff != m->effect.buff;
                if (useful) return support(m, int32_t(i));
            }
            if (const Move* m = sp_for(5)) {
                std::vector<size_t> bare;
                for (const size_t k : allies)
                    if (fighters_[k].s.buff == 0) bare.push_back(k);
                if (!bare.empty()) return support(m, int32_t(bare[draw() % bare.size()]));
            }
        }
    }
    // otherwise walk to one of three distances from the nearest foe (the strategy's walk row), for whole steps
    const uint32_t d = draw();
    f.plan = Plan::Walk;
    f.keep_at = Pace::keep_at[d < row.walk[0] ? 0 : d < row.walk[1] ? 1 : 2];
    const uint32_t step = Pace::step_min + draw() % Pace::step_span;
    f.walk_left = std::max<uint32_t>(1, (f.wait + step - 1) / step) * step + 1;  // measured: 81 = 4 × 20 + 1
}

std::vector<BattleEvent> Battle::tick() {
    if (over_) return {};
    // rever: the orders given before this tick, as they were (the meter and the orders' generator are where they were)
    while (next_scheduled_ < scheduled_.size() && scheduled_[next_scheduled_].tick <= ticks_) {
        const Order& o = scheduled_[next_scheduled_++];
        const OrderAnswer a = o.tick == ticks_ ? order(o.kind, o.fighter, o.target) : OrderAnswer{false, false, "late", 0};
        if (!a.accepted)
            std::fprintf(stderr, "rever: order %s(%u, %d) at %u dropped: %s\n", order_name(o.kind), o.fighter, o.target,
                         o.tick, a.refusal.c_str());
    }
    // the orders given since the last tick come first (docs/plano-remake-ordens.md)
    std::vector<BattleEvent> out = std::move(pending_);
    pending_.clear();
    ticks_++;
    for (Fighter& f : fighters_) f.x0 = f.x, f.y0 = f.y;
    for (size_t i = 0; i < fighters_.size() && !over_; i++)
        if (!fighters_[i].down) step(i, out);
    if (!over_ && ticks_ >= kBattleTicks) finish_time_up(out);
    if (over_) return out;
    fill_meter(out);
    // the orders' lengths, at the tick's end: each holds for its whole count of ticks (invented: docs/desenho-remake-ordens.md, "As ordens";
    // docs/notes/ordens.md, "Decisões")
    for (Fighter& f : fighters_) {
        if (f.focus_ticks && --f.focus_ticks == 0) f.focus = -1;
        if (f.retreat_ticks) f.retreat_ticks--;
    }
    return out;
}

void Battle::fill_meter(const std::vector<BattleEvent>& events) {
    // invented: docs/desenho-remake-ordens.md, "O medidor": the time, and the strikes taken and landed (a status's
    // damage has no actor and is no strike)
    uint32_t gain = ticks_ % kMeterTicksPerPoint == 0 ? 1 : 0;
    for (const BattleEvent& e : events) {
        if ((e.kind != BattleEventKind::Hit && e.kind != BattleEventKind::NoDamage) || e.actor < 0 || e.target < 0)
            continue;
        if (fighters_[size_t(e.target)].side == 0) gain += kMeterHitTaken;
        if (fighters_[size_t(e.actor)].side == 0) gain += kMeterHitLanded;
    }
    meter_ = std::min(kMeterMax, meter_ + gain);
}

const char* order_name(OrderKind k) {
    switch (k) {
        case OrderKind::Focus: return "focus";
        case OrderKind::Strong: return "strong";
        case OrderKind::Retreat: return "retreat";
        case OrderKind::Cheer: return "cheer";
    }
    return "";
}

std::optional<OrderKind> order_kind(std::string_view name) {
    for (const OrderKind k : {OrderKind::Focus, OrderKind::Strong, OrderKind::Retreat, OrderKind::Cheer})
        if (name == order_name(k)) return k;
    return std::nullopt;
}

uint32_t Battle::cost(OrderKind k) { return kOrderCost[size_t(k)]; }

void Battle::schedule(std::vector<Order> orders) {
    scheduled_ = std::move(orders);
    next_scheduled_ = 0;
}

std::string Battle::refusal(OrderKind kind, uint32_t fighter, int32_t target) const {
    if (over_) return "over";
    if (fighter >= fighters_.size() || fighters_[fighter].side != 0 || fighters_[fighter].down) return "fighter";
    const Fighter& f = fighters_[fighter];
    if (kind == OrderKind::Focus) {
        if (target < 0 || size_t(target) >= fighters_.size() || fighters_[size_t(target)].side != 1 ||
            fighters_[size_t(target)].down)
            return "target";
    } else if (kind != OrderKind::Cheer && (f.strong || f.retreat_ticks > 0)) {
        // one Strong or Retreat at a time a fighter; Cheer is never pending and never waits (invented: docs/desenho-remake-ordens.md, the
        // table's "Recusada quando: —" and "Animar sempre funciona")
        return "pending";
    }
    if (kind == OrderKind::Strong) {  // an attack special whose cost the whole TP pays (invented: <=, not the choice's <)
        bool any = false;
        for (const auto& list : f.specials)
            for (const Move* m : list) any = any || int64_t(m->tp_cost) <= f.tp;
        if (!any) return "no_special";
    }
    if (meter_ < cost(kind)) return "meter";
    return "";
}

bool Battle::obeys(const Fighter& f, OrderKind kind) {
    // invented: docs/desenho-remake-ordens.md, "A obediência pela natureza": one draw of the orders' own generator for
    // every fighter an order goes to; rage blocks Focus and Retreat, fear Focus and Strong, then the nature's chance
    const uint32_t r = Rng{order_rng_}.below(100);
    if (f.s.buff2 == kRage && (kind == OrderKind::Focus || kind == OrderKind::Retreat)) return false;
    if (f.s.buff2 == kFear && (kind == OrderKind::Focus || kind == OrderKind::Strong)) return false;
    return r >= kIgnoreChance[std::min<size_t>(f.nature, kIgnoreChance.size() - 1)][size_t(kind)];
}

OrderAnswer Battle::order(OrderKind kind, uint32_t fighter, int32_t target) {
    OrderAnswer a;
    a.cost = cost(kind);
    a.refusal = refusal(kind, fighter, target);
    if (!a.refusal.empty()) return a;
    a.accepted = true;
    if (kind != OrderKind::Focus) target = -1;
    std::vector<size_t> to;
    for (size_t k = 0; k < fighters_.size(); k++)
        if (kind == OrderKind::Focus ? fighters_[k].side == 0 && !fighters_[k].down : k == fighter) to.push_back(k);
    for (const size_t k : to) {
        Fighter& f = fighters_[k];
        const bool obeyed = obeys(f, kind);
        a.recipients.push_back({uint32_t(k), obeyed});
        pending_.push_back({BattleEventKind::Order, ticks_, int32_t(k), target, order_name(kind), obeyed ? 1 : 0, false});
        if (!obeyed) continue;
        a.obeyed = true;
        // the marks; the effect comes in the next tick, through the choice (invented: docs/desenho-remake-ordens.md)
        if (kind == OrderKind::Focus) {
            f.focus = target;
            f.focus_ticks = kFocusTicks;
            continue;
        }
        if (kind == OrderKind::Strong) f.strong = true;
        if (kind == OrderKind::Retreat) f.retreat_ticks = kRetreatTicks;
        if (kind == OrderKind::Cheer) f.s.buff2 = 0, f.status_ticks = 0, f.skip_next = false;
        // a walk or an approach is cut, a strike already begun or a hold is not: choose as soon as it is free
        // (invented: docs/desenho-remake-ordens.md, "As ordens": "Andar é interrompido")
        if (f.plan == Plan::Walk || f.plan == Plan::Attack) f.plan = Plan::None;
        f.decide = true;
    }
    meter_ -= a.obeyed ? a.cost : a.cost / 2;
    orders_.push_back({ticks_, kind, fighter, target});
    return a;
}

std::vector<BattleEvent> Battle::run_to_end() {
    std::vector<BattleEvent> all;
    while (!over_) {
        const auto t = tick();
        all.insert(all.end(), t.begin(), t.end());
    }
    return all;
}

void Battle::step(size_t i, std::vector<BattleEvent>& out) {
    Fighter& f = fighters_[i];
    f.moved = false;
    if (f.buff_ticks && --f.buff_ticks == 0) f.s.buff = 0;
    if (f.provoke_ticks) f.provoke_ticks--;
    if (f.cooldown) f.cooldown--;  // ov019 counts +0x24 and +0x28 down every frame, in any state
    if (f.wait) f.wait--;
    if (f.s.buff2) {
        // rom-facts "Estados": 7 and 13 lose 3 % of the max HP every 180 frames, 14 loses 5 % every 10
        f.status_clock++;
        int32_t loss = 0;
        if ((f.s.buff2 == 7 || f.s.buff2 == 13) && f.status_clock % 180 == 0) loss = f.s.max_hp * 3 / 100;
        if (f.s.buff2 == 14 && f.status_clock % 10 == 0) loss = f.s.max_hp * 5 / 100;
        if (loss > 0) {
            f.s.hp -= loss;
            out.push_back({BattleEventKind::Hit, ticks_, -1, int32_t(i), "", loss, false});
            if (f.s.hp < 1) {
                f.s.hp = 0;
                fall_check(i, out);
                return;
            }
        }
        if (f.status_ticks && --f.status_ticks == 0) f.s.buff2 = 0;
    }
    if (f.hurt_ticks) {  // held and pushed; a choice as the hold ends
        f.x = int32_t(std::clamp<int64_t>(int64_t(f.x) + f.knock_x, 0, Pace::width));
        f.y = int32_t(std::clamp<int64_t>(int64_t(f.y) + f.knock_y, 0, Pace::height));
        if (--f.hurt_ticks == 0) f.decide = true;
        return;
    }
    if (f.anim_ticks) {
        f.anim_ticks--;
        if (f.impact_in && --f.impact_in == 0 && impact(i, out)) return;
        if (f.anim_ticks == 0) f.decide = true;
        return;
    }
    if (f.plan == Plan::None) {
        if (f.wait && !f.decide) return;
        f.decide = false;
        choose(i);
        if (f.plan == Plan::None) return;
    }
    const auto move_toward = [&](int32_t tx, int32_t ty, int64_t step, bool away) {
        int64_t dx = int64_t(tx) - f.x, dy = int64_t(ty) - f.y;
        if (away) dx = -dx, dy = -dy;
        int64_t len = isqrt(dx * dx + dy * dy);
        if (len == 0) dx = f.side == 0 ? -1 : 1, dy = 0, len = 1;
        if (!away) step = std::min(step, len);
        f.x = int32_t(std::clamp<int64_t>(f.x + dx * step / len, 0, Pace::width));
        f.y = int32_t(std::clamp<int64_t>(f.y + dy * step / len, 0, Pace::height));
        f.moved = true;
    };
    int64_t speed = int64_t(f.scale) * Pace::walk_per_scale / 1000;
    if (f.s.buff == kSpeedBuff) speed = speed * 5 / 4;
    if (slowed(f.s.buff2)) speed /= 2;
    switch (f.plan) {
        case Plan::Attack: {
            const int32_t foe = nearest_foe(i);
            const bool taunted = foe >= 0 && fighters_[size_t(foe)].provoke_ticks > 0;
            // a Focus order holds; a taunt beats it (invented: docs/notes/ordens.md, "Decisões")
            if (f.focus >= 0 && !taunted) f.target = f.focus;
            else if (f.target < 0 || fighters_[size_t(f.target)].down || (taunted && f.target != foe)) f.target = foe;
            if (f.target < 0) {
                f.plan = Plan::None;
                return;
            }
            const Fighter& t = fighters_[size_t(f.target)];
            // the strike once in reach, measured from the places at the tick's start (ov019 decides every fighter and
            // then moves them): two fighters closing in strike in the same tick, and side 0's lands first
            const int64_t reach = reach_of(*f.move);
            if (dist2(f.x0, f.y0, t.x0, t.y0) > reach * reach) {
                move_toward(t.x, t.y, speed, false);
                return;
            }
            strike(i);
            return;
        }
        case Plan::Support:
            support(i, out);
            return;
        case Plan::Walk: {
            const int32_t foe = nearest_foe(i);
            if (foe < 0 || f.walk_left == 0) {  // the walk's steps are done: choose again
                f.plan = Plan::None;
                f.decide = foe >= 0;
                return;
            }
            f.walk_left--;
            const Fighter& t = fighters_[size_t(foe)];
            const int64_t d = isqrt(dist2(f.x, f.y, t.x, t.y));
            // a Retreat only steps away: farther than its line already, it stands (invented: docs/desenho-remake-ordens.md, "As ordens")
            const bool closer = d > f.keep_at + speed && f.retreat_ticks == 0;
            if (d < f.keep_at - speed || closer) move_toward(t.x, t.y, speed, d < f.keep_at);
            return;
        }
        case Plan::None: return;
    }
}

void Battle::strike(size_t i) {
    Fighter& f = fighters_[i];
    const Move& m = *f.move;
    const bool special = m.cls == MoveClass::Special;
    f.anim = special ? Anim::Special : Anim::Attack;
    f.anim_ticks = special ? Pace::special_ticks : Pace::attack_ticks;
    f.impact_in = special ? Pace::special_impact_ticks : Pace::impact_ticks;
    f.cooldown = cooldown_of(f, special);
    f.plan = Plan::None;
    f.strong = false;  // a Strong order is spent when its special begins (invented: docs/notes/ordens.md, "Decisões")
}

bool Battle::impact(size_t i, std::vector<BattleEvent>& out) {
    Fighter& f = fighters_[i];
    const Move& m = *f.move;
    const int32_t target = f.target;
    if (target < 0 || fighters_[size_t(target)].down) return false;
    // a target that left the move's reach (× 3 / 2: Pace::slack) by the impact is missed
    const Fighter& t = fighters_[size_t(target)];
    const int64_t reach = reach_of(m) * Pace::slack / 2;
    if (dist2(f.x, f.y, t.x, t.y) > reach * reach) return false;
    // the area: the target, the foes within the radius of it, or every foe; a normal without an area lands on every
    // foe within the same reach of the attacker (rom-facts "Ritmo da luta": a quarter of the strikes on three foes
    // landed on two or three in one frame)
    const bool swing = m.area.kind == Area::Single && m.cls == MoveClass::Physical;
    std::vector<size_t> victims;
    for (size_t k = 0; k < fighters_.size(); k++) {
        const Fighter& o = fighters_[k];
        if (o.side == f.side || o.down) continue;
        const bool in = m.area.kind == Area::All ||
                        (m.area.kind == Area::Radius &&
                         dist2(t.x, t.y, o.x, o.y) <= int64_t(m.area.radius) * m.area.radius) ||
                        (swing && dist2(f.x, f.y, o.x, o.y) <= reach * reach) || int32_t(k) == target;
        if (in) victims.push_back(k);
    }
    // invented: the TP goes when the move lands; a strike cut by a hit or missed costs none
    if (!victims.empty()) f.tp = std::max<int32_t>(0, f.tp - int32_t(m.tp_cost));
    for (const size_t v : victims)
        if (hit(i, v, m, out)) return true;
    return false;
}

bool Battle::hit(size_t a, size_t v, const Move& m, std::vector<BattleEvent>& out) {
    Fighter& attacker = fighters_[a];
    Fighter& victim = fighters_[v];
    if (victim.down) return false;
    const BattleTables& t = data_->tables();
    if (m.kind == 5) {  // rom-facts "Luta", step 8: type 5 takes no HP
        out.push_back({BattleEventKind::NoDamage, ticks_, int32_t(a), int32_t(v), m.id, 0, false});
        return false;
    }
    // the two draws only when there is damage (step 6)
    DamageResult r = damage(t, attacker.s, victim.s, m, field_, adjust_, 0, 0);
    if (!r.no_damage) {
        const uint32_t crit = draw(), variation = draw();
        r = damage(t, attacker.s, victim.s, m, field_, adjust_, crit, variation);
    }
    // step 8: the HP loses x with no floor at 0 on the way, so a hit below 1 can give HP; then at most the max
    const int64_t hp = std::min<int64_t>(int64_t(victim.s.hp) - r.amount, victim.s.max_hp);
    victim.s.hp = int32_t(std::max<int64_t>(hp, INT32_MIN));
    out.push_back({r.no_damage ? BattleEventKind::NoDamage : BattleEventKind::Hit, ticks_, int32_t(a), int32_t(v),
                   m.id, r.amount, r.critical});
    if (r.no_damage && r.guard && !attacker.down) set_status(a, kFear, out);
    if (!r.no_damage) {
        const bool special = m.cls == MoveClass::Special;
        victim.rage += special ? kRageSpecial : kRagePhysical;
        // held (the original's state 0x17) and pushed away from the attacker; a strike not landed yet is lost
        victim.hurt_ticks = special ? Pace::special_hurt_ticks : Pace::hurt_ticks;
        victim.anim_ticks = 0;
        victim.impact_in = 0;
        victim.plan = Plan::None;
        int64_t dx = int64_t(victim.x) - attacker.x, dy = int64_t(victim.y) - attacker.y;
        int64_t len = isqrt(dx * dx + dy * dy);
        if (len == 0) dx = victim.side == 0 ? -1 : 1, dy = 0, len = 1;
        const int64_t push = (special ? Pace::special_knock : Pace::knock) / int64_t(victim.hurt_ticks);
        victim.knock_x = int32_t(dx * push / len);
        victim.knock_y = int32_t(dy * push / len);
    }
    if (victim.s.hp < 1) {
        victim.s.hp = 0;
        return fall_check(v, out);
    }
    // step 9's status, then the nature's rage (status 1 when the counter passes its threshold)
    if (!r.no_damage && m.status != 0) {
        const uint32_t d = draw();
        if (status_lands(t, attacker.s, victim.s, m, d) && m.status < kStatusOfMove.size())
            set_status(v, kStatusOfMove[m.status], out);
    }
    const auto& threshold = t.nature_rage[std::min<size_t>(victim.nature, t.nature_rage.size() - 1)];
    if (threshold && victim.s.buff2 == 0 && victim.rage > *threshold) {
        victim.rage = 0;  // invented: the original's counter after the rage was not read
        set_status(v, kRage, out);
    }
    return false;
}

void Battle::set_status(size_t i, uint32_t status, std::vector<BattleEvent>& out) {
    Fighter& f = fighters_[i];
    if (f.down || f.s.hp <= 0) return;  // a status never enters a fighter with HP 0
    const BattleTables& t = data_->tables();
    f.s.buff2 = status;
    f.status_ticks = status < t.status_ticks.size() ? t.status_ticks[status] : 0;
    f.status_clock = 0;
    f.rage += kRageStatus;
    if (loses_turn(status)) f.skip_next = true;
    if (ends_at_choice(status) && f.plan != Plan::None) {  // interrupted: back to waiting for the next choice
        f.plan = Plan::None;
        f.wait = action_wait(f);
    }
    out.push_back({BattleEventKind::Status, ticks_, -1, int32_t(i), "", int32_t(status), false});
}

bool Battle::support(size_t i, std::vector<BattleEvent>& out) {
    Fighter& f = fighters_[i];
    const Move& m = *f.move;
    const SupportEffect& e = m.effect;
    f.tp = std::max<int32_t>(0, f.tp - int32_t(m.tp_cost));
    f.anim = Anim::Special;
    f.anim_ticks = Pace::support_ticks;
    f.cooldown = cooldown_of(f, false);  // invented: an SP waits as a normal strike (measured only for strikes)
    f.plan = Plan::None;
    std::vector<size_t> targets;
    const bool all = e.all || m.target == Target::Allies;
    for (size_t k = 0; k < fighters_.size(); k++)
        if (fighters_[k].side == f.side && !fighters_[k].down && (all || int32_t(k) == f.target)) targets.push_back(k);
    for (const size_t k : targets) {
        Fighter& o = fighters_[k];
        int32_t amount = 0;
        switch (e.kind) {
            case SupportEffect::Heal: {
                const int32_t before = o.s.hp;
                o.s.hp = int32_t(std::min<int64_t>(int64_t(o.s.hp) + e.amount, o.s.max_hp));
                amount = o.s.hp - before;
                break;
            }
            case SupportEffect::Refresh:
                o.s.buff2 = 0, o.status_ticks = 0, o.skip_next = false;
                break;
            case SupportEffect::Buff:  // one buff at a time (ov019:0x0211C2A8)
                o.s.buff = e.buff;
                o.buff_ticks = e.ticks ? e.ticks : kBuffTicks;
                amount = int32_t(e.buff);
                break;
            case SupportEffect::Provoke:
                o.provoke_ticks = e.ticks ? e.ticks : Pace::provoke_ticks;
                break;
            default: break;
        }
        out.push_back({BattleEventKind::Support, ticks_, int32_t(i), int32_t(k), m.id, amount, false});
    }
    return false;
}

bool Battle::fall_check(size_t v, std::vector<BattleEvent>& out) {
    Fighter& f = fighters_[v];
    // the revive SP (ov019:0x0211B60C): with one whose cost is below the TP, the HP comes back to its share of the max
    for (const SpChoice& c : f.sps) {
        if (c.category != 7 || int32_t(c.move->tp_cost) >= f.tp) continue;
        f.tp -= int32_t(c.move->tp_cost);
        f.s.hp = std::max<int32_t>(1, int32_t(int64_t(f.s.max_hp) * c.move->effect.amount / 100));
        out.push_back({BattleEventKind::Support, ticks_, int32_t(v), int32_t(v), c.move->id, f.s.hp, false});
        return false;
    }
    f.down = true;
    f.plan = Plan::None;
    // the fallen's orders end, and a Focus on it lapses: back to the nearest foe (invented: docs/desenho-remake-ordens.md, "As ordens")
    f.focus = -1, f.focus_ticks = 0, f.retreat_ticks = 0, f.strong = false;
    for (Fighter& o : fighters_)
        if (o.focus == int32_t(v)) o.focus = -1, o.focus_ticks = 0;
    f.anim_ticks = 0, f.hurt_ticks = 0, f.impact_in = 0;
    f.s.buff2 = 0, f.status_ticks = 0, f.provoke_ticks = 0;
    out.push_back({BattleEventKind::Fell, ticks_, -1, int32_t(v), "", 0, false});
    for (const Fighter& o : fighters_)
        if (o.side == f.side && !o.down) return false;
    end(1 - f.side, out);  // the first side emptied loses
    return true;
}

void Battle::finish_time_up(std::vector<BattleEvent>& out) {
    // rom-facts "Fim por tempo": the larger fraction of HP wins, a tie is the player's loss; with more than one
    // fighter, each side's fraction of its summed HP (the design's reserve, "fração de HP somado": seen only 1 v 1).
    // Exact: hp0 / max0 > hp1 / max1 compared as hp0 × max1 > hp1 × max0.
    time_up_ = true;
    out.push_back({BattleEventKind::TimeUp, ticks_, -1, -1, "", 0, false});
    std::array<int64_t, 2> hp{}, max_hp{};
    for (const Fighter& f : fighters_) {
        hp[f.side] += std::max(f.s.hp, 0);
        max_hp[f.side] += f.s.max_hp;
    }
    end(hp[0] * max_hp[1] > hp[1] * max_hp[0] ? 0 : 1, out);
}

void Battle::end(uint32_t winner, std::vector<BattleEvent>& out) {
    over_ = true;
    player_won_ = winner == 0;
    for (Fighter& f : fighters_) f.won = f.side == winner && !f.down;
    out.push_back({BattleEventKind::End, ticks_, -1, -1, "", int32_t(winner), false});
}

uint32_t Battle::seconds_left() const {
    return ticks_ >= kBattleTicks ? 0 : kBattleSeconds - ticks_ / kTicksPerSecond;
}

std::vector<FighterView> Battle::view() const {
    std::vector<FighterView> v;
    for (const Fighter& f : fighters_) {
        FighterView w;
        w.side = f.side;
        w.slot = f.slot;
        w.species = f.species;
        w.x = f.x;
        w.y = f.y;
        w.hp = f.s.hp;
        w.tp = f.tp;
        w.max_hp = f.s.max_hp;
        w.max_tp = f.max_tp;
        w.down = f.down;
        w.status = f.s.buff2;
        w.buff = f.s.buff;
        w.strategy = f.strategy;
        w.order = f.retreat_ticks ? int8_t(OrderKind::Retreat) : f.strong ? int8_t(OrderKind::Strong) : int8_t(-1);
        w.focus = f.focus_ticks ? f.focus : -1;
        w.order_ticks = f.retreat_ticks ? f.retreat_ticks : f.focus_ticks;
        w.anim = f.down ? Anim::Down
                 : f.won ? Anim::Win
                 : f.anim_ticks ? f.anim
                 : f.hurt_ticks ? Anim::Hurt
                 : f.moved ? Anim::Walk
                           : Anim::Idle;
        if ((w.anim == Anim::Attack || w.anim == Anim::Special) && f.move) w.move = f.move->id;
        v.push_back(std::move(w));
    }
    return v;
}

BattleResult Battle::result() const {
    BattleResult r;
    r.player_won = player_won_;
    r.time_up = time_up_;
    r.ticks = ticks_;
    for (const Fighter& f : fighters_)
        (f.side == 0 ? r.player : r.rival).push_back({f.digimon, f.s.hp, f.tp, f.down});
    return r;
}

void Battle::set_strategy(uint32_t fighter, Strategy s) {
    if (fighter < fighters_.size()) fighters_[fighter].next_strategy = s;
}

}  // namespace remake::core
