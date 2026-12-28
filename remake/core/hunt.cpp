#include "hunt.hpp"

#include <algorithm>

#include "calendar.hpp"
#include "evolution.hpp"
#include "titles.hpp"

namespace remake::core {

namespace {

bool is_open(const Farm& f, const Gate& g) {
    // ov008:0x02114A58 opens a gate of kind 1 when the rank reaches its value and of kind 2 when its title is won; the
    // flags it keeps (tamer +0x2B8) follow from the rank and the titles won, which never go back
    switch (g.unlock) {
        case Unlock::Always: return true;
        case Unlock::Rank: return f.rank >= g.value;
        case Unlock::Title:
            return std::any_of(f.titles_won.begin(), f.titles_won.end(),
                               [&](const TitleWin& w) { return w.id == g.title; });
        case Unlock::Password: return false;  // kind 3 (arm9:0x0208F804): no gate of the table uses it
    }
    return false;
}

constexpr Category kAp[] = {Category::Heat, Category::Cold, Category::Thunder, Category::Light, Category::Darkness};

bool is_petimon(const SpeciesTable& t, const std::string& id) {
    const Species* s = t.find(id);
    return s && s->index && *s->index == kPetimonIndex;
}

}  // namespace

std::vector<GateView> gates(const Farm& f, const HuntData& h) {
    std::vector<GateView> out;
    const uint32_t now = minute_of_day(f.clock);
    for (const Gate& g : h.gates())
        out.push_back(GateView{g.id, g.index, g.fee, is_open(f, g), is_night(g, now), g.unlock, g.value, g.title});
    return out;
}

bool is_night(const Gate& g, uint32_t minute_of_day) {
    // the turn's phase in millionths: (minute - 420) / 900 of the played day plus the longitude in thousandths
    // (invented: docs/desenho-remake-caca.md, "A noite"; Dina Plains' 200 gives night 11:30 to 19:00, as probed)
    const int64_t m = int64_t(minute_of_day) - int64_t(kDayStart);
    const int64_t turn = int64_t(kDayEnd - kDayStart) * 1000;
    int64_t phase = (m * 1000 + int64_t(g.longitude) * int64_t(kDayEnd - kDayStart)) % turn;
    if (phase < 0) phase += turn;
    return phase >= turn / 2;
}

uint32_t hunt_minutes(uint32_t minute_of_day) {
    // the hunt's clock showed min(8 h, the time to 22:00) (docs/desenho-remake-caca.md, "O tempo": probed at 9:00,
    // 15:00 and 20:00)
    if (minute_of_day < kDayStart || minute_of_day >= kDayEnd) return 0;
    return std::min(kHuntMaxMinutes, kDayEnd - minute_of_day);
}

bool can_fight(const Digimon& d, const SpeciesTable& species) {
    const Species* s = species.find(d.species);
    return s && s->battle.has_value();
}

bool can_partner(const Digimon& d, const SpeciesTable& species) {
    return !d.injured && !d.sick && !d.near_death && !d.resting && can_fight(d, species);
}

std::vector<uint32_t> partners(const Farm& f, const SpeciesTable& species) {
    std::vector<uint32_t> out;
    for (size_t i = 0; i < f.digimon.size(); i++)
        if (can_partner(f.digimon[i], species)) out.push_back(uint32_t(i));
    return out;
}

namespace {

// The partner `partner` names (-1: the first that can be), or -1 when it cannot be the partner or there is none.
int32_t partner_of(const Farm& f, const SpeciesTable& species, int32_t partner) {
    if (partner < 0) {
        const std::vector<uint32_t> all = partners(f, species);
        return all.empty() ? -1 : int32_t(all[0]);
    }
    if (size_t(partner) >= f.digimon.size() || !can_partner(f.digimon[size_t(partner)], species)) return -1;
    return partner;
}

// A wild Digimon as a fighter of side 1: its record's stats, HP as it is, TP and nature.
Combatant wild_combatant(const Digimon& d) {
    Combatant c;
    c.species = d.species;
    c.hp = d.hp;
    c.tp = d.tp;
    c.max_hp = d.max_hp;
    c.max_tp = d.max_tp;
    c.attack = d.attack;
    c.defense = d.defense;
    c.wisdom = d.wisdom;
    c.speed = d.speed;
    c.ap = {d.heat, d.cold, d.thunder, d.light, d.darkness};
    c.sp = d.sp;
    c.nature = d.nature;
    return c;
}

// The battle's status of one that sleeps, is stunned or blind in the hunt (invented: docs/desenho-remake-loja.md, "Na
// luta"): 3 loses the next action, 2 is fear (docs/rom-facts.md, "Estados").
uint32_t battle_status(WildStatus s) {
    switch (s) {
        case WildStatus::Sleep:
        case WildStatus::Stun: return 3;
        case WildStatus::Blind: return 2;
        case WildStatus::Poison: return 7;  // 3% of the max HP every 180 ticks (battle.cpp)
        case WildStatus::None: break;
    }
    return 0;
}

// An item's hits on one wild Digimon (invented: docs/desenho-remake-loja.md, "Tiros e bombas"): each takes its power in
// HP, not below 0; a status replaces the one before, a hit without one wakes a sleeper, and one down has none.
ItemHit hit_with(const ItemDef& d, Wild& w, uint32_t index) {
    Digimon& r = w.record;
    r.hp -= std::min(r.hp, d.hits * d.power);
    if (d.status != WildStatus::None) w.status = d.status;
    else if (w.status == WildStatus::Sleep) w.status = WildStatus::None;
    if (r.hp == 0) w.status = WildStatus::None;
    return ItemHit{index, r.hp, r.hp == 0, w.status};
}

}  // namespace

HuntRefusal can_hunt(const Farm& f, const HuntData* h, const SpeciesTable& species, std::string_view gate,
                     int32_t partner) {
    if (!h) return HuntRefusal::NoData;
    const Gate* g = h->gate(gate);
    if (!g) return HuntRefusal::NoSuchGate;
    if (!is_open(f, *g)) return HuntRefusal::Closed;
    // invented: docs/desenho-remake-caca.md, "Pouco tempo" (the original would let a one-minute hunt start)
    if (hunt_minutes(minute_of_day(f.clock)) < kHuntMinMinutes) return HuntRefusal::TooLate;
    // ov012:0x02117290 refuses when the funds (tamer +0x4D4) are below the fee
    if (f.money < g->fee) return HuntRefusal::NoMoney;
    // invented: docs/desenho-remake-caca.md, "Revisão de 2026-12-25" (capturing takes a fight)
    if (partner_of(f, species, partner) < 0) return HuntRefusal::NoPartner;
    return HuntRefusal::None;
}

std::vector<Habitat> habitats(const HuntData& data, std::string_view species) {
    std::vector<Habitat> out;
    for (const Gate& g : data.gates()) {
        Habitat h{&g, {}};
        for (size_t night = 0; night < 2; night++)
            for (size_t season = 0; season < 4; season++)
                for (const WildEntry& e : g.lists[night][season].entries)
                    if (e.species == species) h.seasons[night] |= uint8_t(1u << season);
        if (h.seasons[0] || h.seasons[1]) out.push_back(h);
    }
    return out;
}

std::vector<std::string> draw_wild(const WildList& list, const SpeciesTable& species, Rng& rng) {
    // ov000:0x021216A4: the list expanded by weight; each draw (channel 0xB4) takes an index of it not taken yet, or any
    // index once 100 draws have been made; a Petimon is created only when a draw of channel 0xB2 modulo 10 is 7 (else
    // nothing is created and the loop draws again); after each accepted index a draw modulo 3 equal to 0 adds a copy
    // of the same species and one more to the total, while the total is not reached yet and never for a Petimon
    std::vector<std::string> expanded;
    for (const WildEntry& e : list.entries)
        for (uint32_t k = 0; k < e.weight; k++) expanded.push_back(e.species);
    std::vector<std::string> created;
    if (expanded.empty()) return created;  // the original would divide by zero: no gate's list is empty of entries
    std::vector<uint32_t> taken;
    uint32_t total = list.count, tries = 0;
    while (created.size() < total) {
        const uint32_t i = rng.below(uint32_t(expanded.size()));
        const bool free = std::find(taken.begin(), taken.end(), i) == taken.end();
        const bool accept = free || tries > 99;
        tries++;
        if (!accept) continue;
        const std::string& s = expanded[i];
        const bool petimon = is_petimon(species, s);
        if (!petimon || rng.below(10) == 7) {
            created.push_back(s);
            taken.push_back(i);
        }
        if (rng.below(3) == 0 && created.size() < total && !petimon) {
            created.push_back(s);  // the herd's copy marks no index (ov000:0x021216A4)
            total++;
        }
    }
    return created;
}

Digimon wild_record(const Species& s, const GrowthData& g, Rng& rng) {
    Digimon d;
    d.species = s.id;
    d.stage = s.stage;
    d.care = s.care;
    const Rules& r = g.rules();
    if (r.loaded) {
        // arm9:0x020618E8: each of HP, TP, attack, defense, wisdom and speed is its level's row plus a draw (channels
        // 0xB7..0xBC) below half the step to the next row, HP in steps of 10
        uint32_t* stats[6] = {&d.max_hp, &d.max_tp, &d.attack, &d.defense, &d.wisdom, &d.speed};
        for (size_t c = 0; c < 6; c++) {
            const uint32_t n = std::min<uint32_t>(s.stat_levels[c], uint32_t(r.stat_table.size() - 1));
            const uint32_t next = std::min<uint32_t>(n + 1, uint32_t(r.stat_table.size() - 1));
            const uint32_t base = r.stat_table[n][c];
            const uint32_t band = r.stat_table[next][c] > base ? (r.stat_table[next][c] - base) / 2 : 0;
            uint32_t v = base;
            if (c == 0) {
                if (band / 10) v += 10 * rng.below(band / 10);
            } else if (band) {
                v += rng.below(band);
            }
            *stats[c] = v;
        }
        // the AP's rule of arm9:0x020618E8 was not read: their range's low end, as a hatching (evolution.cpp)
        int32_t* ap[5] = {&d.heat, &d.cold, &d.thunder, &d.light, &d.darkness};
        for (size_t k = 0; k < 5; k++) *ap[k] = g.range(s, kAp[k]).min;
    }
    d.hp = d.max_hp;
    d.tp = d.max_tp;
    // a drawn nature (channel 0xB5), without the species' pull, which the remake's table does not carry (as
    // add_opponents)
    d.nature = rng.below(8);
    return d;
}

uint32_t HuntSession::card_used(const SpeciesTable& species) const {
    uint32_t g = 0;
    for (uint32_t i : card)
        if (const Species* s = species.find(wild[i].record.species)) g += s->size;
    return g;
}

void HuntSession::tick(uint32_t minutes) {
    // "you are automatically recalled when time is up" (help text): over() ends the hunt
    minutes_left -= std::min(minutes, minutes_left);
}

HuntAction HuntSession::fight_refusal(uint32_t i, const Farm& f, const SpeciesTable& species) const {
    // invented: docs/desenho-remake-caca.md, "Revisão de 2026-12-25" ("Lutar")
    if (over()) return HuntAction::Over;
    if (!bomb.empty()) return HuntAction::FuseLit;
    if (i >= wild.size()) return HuntAction::NoSuchWild;
    if (wild[i].caught) return HuntAction::Caught;
    if (wild[i].record.stage > max_stage) return HuntAction::TooStrong;
    if (wild[i].record.hp == 0) return HuntAction::Down;
    if (!can_fight(wild[i].record, species)) return HuntAction::NoFight;
    if (partner < 0 || size_t(partner) >= f.digimon.size() || !can_partner(f.digimon[size_t(partner)], species))
        return HuntAction::NoPartner;
    if (partner_down) return HuntAction::PartnerDown;
    return HuntAction::None;
}

std::optional<BattleSetup> HuntSession::fight(uint32_t i, const Farm& f, const BattleData& data, HuntAction& why) {
    why = fight_refusal(i, f, data.species());
    if (why != HuntAction::None) return std::nullopt;
    BattleSetup s;
    s.seed = Rng{rng}.next();
    s.sides[0] = player_side(f, {uint32_t(partner)}, {Strategy::Normal});
    s.sides[0][0].tp = std::min(partner_tp, s.sides[0][0].max_tp);
    s.sides[0][0].boost = 0;  // the protein waits for a battle of the farm's: the original's hunt has no fight
    s.sides[1].push_back(wild_combatant(wild[i].record));
    s.sides[1][0].status = battle_status(wild[i].status);
    wild[i].status = WildStatus::None;
    s.field = data.free_field();
    s.kind = data.free_kind();
    return s;
}

void HuntSession::end_fight(uint32_t i, const BattleResult& r, uint32_t wild_hp) {
    if (i >= wild.size()) return;
    Digimon& d = wild[i].record;
    d.hp = std::min(wild_hp, d.max_hp);
    if (!r.player.empty()) {
        partner_tp = uint32_t(std::max(r.player[0].tp, 0));
        if (r.player[0].fell) partner_down = true;  // "Seu parceiro precisa descansar"
    }
    tick(kFightMinutes);
}

HuntAction HuntSession::scan_refusal(uint32_t i, const SpeciesTable& species) const {
    // invented: docs/desenho-remake-caca.md, "Revisão de 2026-12-25" ("Escanear")
    if (over()) return HuntAction::Over;
    if (!bomb.empty()) return HuntAction::FuseLit;
    if (i >= wild.size()) return HuntAction::NoSuchWild;
    if (wild[i].caught) return HuntAction::Caught;
    if (wild[i].record.stage > max_stage) return HuntAction::TooStrong;
    if (wild[i].record.hp > 0 && can_fight(wild[i].record, species)) return HuntAction::NotDown;
    return card_full(i, species) ? HuntAction::CardFull : HuntAction::None;
}

bool HuntSession::card_full(uint32_t i, const SpeciesTable& species) const {
    const Species* s = species.find(wild[i].record.species);
    // text 626: "There is not enough space on the Hunt memory card."
    return card.size() >= kCardSlots || card_used(species) + (s ? s->size : 0) > card_capacity;
}

HuntAction HuntSession::scan(uint32_t i, const SpeciesTable& species) {
    const HuntAction why = scan_refusal(i, species);
    if (why != HuntAction::None) return why;
    wild[i].caught = true;
    card.push_back(i);
    return HuntAction::None;
}

HuntAction HuntSession::use_refusal(const Farm& f, const ShopData& data, std::string_view id, int32_t i) const {
    // invented: docs/desenho-remake-loja.md, "Tiros e bombas" ("Recusas")
    if (over()) return HuntAction::Over;
    if (!bomb.empty()) return HuntAction::FuseLit;
    const ItemDef* d = data.find(id);
    if (!d || !d->in_kit() || d->ground != Ground::None || held(f, id) == 0) return HuntAction::NoItem;
    if (i < 0 || size_t(i) >= wild.size()) return HuntAction::NoSuchWild;
    const Wild& w = wild[size_t(i)];
    if (w.caught) return HuntAction::Caught;
    if (w.record.stage > max_stage) return HuntAction::TooStrong;
    if (w.record.hp == 0) return HuntAction::Down;
    return HuntAction::None;
}

HuntAction HuntSession::use_item(Farm& f, const ShopData& data, std::string_view id, int32_t i,
                                 std::vector<ItemHit>& hits) {
    const HuntAction why = use_refusal(f, data, id, i);
    if (why != HuntAction::None) return why;
    spend(f, id);
    const ItemDef& d = *data.find(id);
    if (d.shelf == Shelf::Bombs) bomb = d.id;
    else hits.push_back(hit_with(d, wild[size_t(i)], uint32_t(i)));
    return why;
}

std::vector<ItemHit> HuntSession::explode(const ShopData& data, const std::vector<uint32_t>& near) {
    std::vector<ItemHit> hits;
    const ItemDef* d = data.find(bomb);
    bomb.clear();
    if (!d || over()) return hits;
    for (size_t k = 0; k < near.size(); k++) {
        const uint32_t i = near[k];
        if (i >= wild.size() || std::find(near.begin(), near.begin() + std::ptrdiff_t(k), i) != near.begin() + std::ptrdiff_t(k))
            continue;
        Wild& w = wild[i];
        if (w.caught || w.record.hp == 0 || w.record.stage > max_stage) continue;
        hits.push_back(hit_with(*d, w, i));
    }
    return hits;
}

void HuntSession::clear_status(uint32_t i) {
    if (i < wild.size()) wild[i].status = WildStatus::None;
}

HuntAction HuntSession::place_refusal(const Farm& f, const ShopData& data, const HuntData& gates,
                                      std::string_view id) const {
    // invented: docs/plano-remake-itens-chao.md, "Regras fechadas aqui" ("Pôr")
    if (over()) return HuntAction::Over;
    if (!bomb.empty()) return HuntAction::FuseLit;
    const ItemDef* d = data.find(id);
    if (!d || d->ground == Ground::None || held(f, id) == 0) return HuntAction::NoItem;
    if (d->ground != Ground::Light) return HuntAction::None;
    if (!night) return HuntAction::NotNight;  // texts 427, 428: the lights work at night
    const Gate* g = gates.gate(gate);
    if (!g || g->lists[1][season].entries.empty()) return HuntAction::NoOne;
    const auto on_field = std::count_if(wild.begin(), wild.end(), [](const Wild& w) { return !w.caught; });
    return uint32_t(on_field) + d->adds > kMostWild ? HuntAction::Crowded : HuntAction::None;
}

HuntAction HuntSession::place(Farm& f, const ShopData& data, const HuntData& gates, const GrowthData& growth,
                              std::string_view id, std::vector<uint32_t>& added) {
    const HuntAction why = place_refusal(f, data, gates, id);
    if (why != HuntAction::None) return why;
    spend(f, id);
    const ItemDef& d = *data.find(id);
    ground.push_back(GroundItem{d.id, false, {}});
    if (d.ground != Ground::Light) return why;
    // the gate's own draw for the night (draw_wild) on the session's generator; its first ones come, and it is drawn
    // again while it gives too few (a list of Petimon alone can give few or none)
    Rng r{rng};
    const WildList& list = gates.gate(gate)->lists[1][season];
    for (uint32_t tries = 0; added.size() < d.adds && tries < 100; tries++)
        for (const std::string& name : draw_wild(list, growth.species(), r)) {
            const Species* sp = growth.species().find(name);
            if (!sp || added.size() >= d.adds) continue;
            added.push_back(uint32_t(wild.size()));
            wild.push_back(Wild{wild_record(*sp, growth, r)});
        }
    rng = r.next();
    return why;
}

HuntAction HuntSession::touch(const ShopData& data, const SpeciesTable& species, uint32_t item, uint32_t i,
                              ItemHit& hit) {
    // invented: docs/desenho-remake-loja.md, "Os itens de chão (c3b)"
    if (over()) return HuntAction::Over;
    const ItemDef* d = item < ground.size() && !ground[item].spent ? data.find(ground[item].id) : nullptr;
    if (!d || d->ground == Ground::Decoy || d->ground == Ground::Light) return HuntAction::NoItem;
    if (i >= wild.size()) return HuntAction::NoSuchWild;
    Wild& w = wild[i];
    if (w.caught) return HuntAction::Caught;
    if (w.record.stage > max_stage) return HuntAction::TooStrong;
    if (w.record.hp == 0) return HuntAction::Down;
    GroundItem& g = ground[item];
    if (d->ground == Ground::Wire) {
        if (std::find(g.touched.begin(), g.touched.end(), i) != g.touched.end()) return HuntAction::Touched;
        g.touched.push_back(i);
    } else if (d->ground == Ground::Catch) {
        // the scan's rules but for its HP (text 436); refused, the trap stays set
        if (w.record.stage > d->max_stage) return HuntAction::TooBig;
        if (card_full(i, species)) return HuntAction::CardFull;
        w.caught = true;
        w.status = WildStatus::None;
        card.push_back(i);
    }
    if (d->ground != Ground::Wire) g.spent = true;
    // an item without power or status only stops the one that touched it: its state stays
    hit = d->power || d->status != WildStatus::None ? hit_with(*d, w, i) : ItemHit{i, w.record.hp, false, w.status};
    return HuntAction::None;
}

std::optional<ItemHit> HuntSession::poison(uint32_t i) {
    if (over() || i >= wild.size() || wild[i].caught || wild[i].status != WildStatus::Poison) return std::nullopt;
    Digimon& r = wild[i].record;
    // battle.cpp's state 7: max_hp * 3 / 100; one at least, so that a small one feels it too (invented: the plan)
    r.hp -= std::min(r.hp, std::max(1u, r.max_hp * 3 / 100));
    if (r.hp == 0) wild[i].status = WildStatus::None;
    return ItemHit{i, r.hp, r.hp == 0, wild[i].status};
}

std::optional<HuntSession> begin_hunt(Farm& f, const HuntData& data, const GrowthData& growth, std::string_view gate,
                                      int32_t partner, HuntRefusal& why, uint32_t card_capacity) {
    why = can_hunt(f, &data, growth.species(), gate, partner);
    if (why != HuntRefusal::None) return std::nullopt;
    const Gate& g = *data.gate(gate);
    // ov012:0x02117290 deducts the fee from the funds (tamer +0x4D4)
    f.money -= g.fee;
    HuntSession s;
    s.gate = g.id;
    s.card_capacity = card_capacity;
    s.partner = partner_of(f, growth.species(), partner);
    s.partner_tp = f.digimon[size_t(s.partner)].tp;
    s.rng = Rng{f.rng}.next();  // invented: docs/plano-remake-caca.md, "O gerador"
    s.left_at = minute_of_day(f.clock);
    s.night = is_night(g, s.left_at);
    s.season = season(f.clock);  // arm9:0x0207B3C0
    s.minutes_total = s.minutes_left = hunt_minutes(s.left_at);
    const auto& ranks = growth.rules().ranks;
    s.max_stage = ranks.empty() ? 6 : ranks[std::min<size_t>(f.rank, ranks.size() - 1)].max_stage;
    Rng r{s.rng};
    // arm9:0x020CCB04: the list of map 2 * gate + night in this season
    for (const std::string& id : draw_wild(g.lists[s.night ? 1 : 0][s.season], growth.species(), r))
        if (const Species* sp = growth.species().find(id)) s.wild.push_back(Wild{wild_record(*sp, growth, r)});
    return s;
}

Digimon arrival(const Digimon& wild, const Species& s) {
    Digimon n;
    n.species = wild.species;
    n.stage = wild.stage;
    n.care = s.care;
    n.max_hp = wild.max_hp;
    n.max_tp = wild.max_tp;
    n.attack = wild.attack;
    n.defense = wild.defense;
    n.wisdom = wild.wisdom;
    n.speed = wild.speed;
    n.heat = wild.heat;
    n.cold = wild.cold;
    n.thunder = wild.thunder;
    n.light = wild.light;
    n.darkness = wild.darkness;
    n.nature = wild.nature;
    n.hp = n.max_hp;
    n.tp = n.max_tp;
    n.satiety = s.care.max_satiety;
    n.next_hunger = kHungerAfterMeal;
    return n;
}

FinishRefusal finish_hunt(Farm& f, const GrowthData& growth, const HuntSession& s, const std::vector<uint32_t>& keep,
                          std::vector<Event>& events) {
    std::vector<bool> seen(s.card.size(), false);
    for (uint32_t k : keep) {
        if (k >= s.card.size() || seen[k]) return FinishRefusal::BadKeep;
        seen[k] = true;
    }
    Farm next = f;
    AwayClock away;
    // the hunt's minutes, from the minute it left (remake/tools/hunt_probe.py home and late: the farm stands still
    // in the hunt, and the base adds the minutes away as units, then the night when 22:00 came)
    clock_away_minutes(next, s.left_at, s.minutes_total - s.minutes_left, away);
    std::vector<Event> out = back_at_base(next, growth, away);
    // the capacity after the minutes: a Digimon may have grown at 07:00
    uint64_t taken = capacity_taken(next, growth);
    std::vector<const Species*> species;
    for (uint32_t k : keep) {
        const Digimon& wild = s.wild[s.card[k]].record;
        const Species* sp = growth.species_for(wild.species, wild.stage);
        species.push_back(sp);
        taken += sp ? sp->size : 0;
    }
    if (taken > capacity_of(next, growth)) return FinishRefusal::OverCapacity;
    for (size_t j = 0; j < keep.size(); j++) {
        const Digimon& wild = s.wild[s.card[keep[j]]].record;
        Digimon n = species[j] ? arrival(wild, *species[j]) : wild;
        next.digimon.push_back(n);
        next.guide.see(n.species);
        Event e{EventKind::Caught, int32_t(next.digimon.size() - 1), next.clock.minutes};
        e.species = n.species;
        out.push_back(e);
    }
    f = std::move(next);
    events.insert(events.end(), out.begin(), out.end());
    return FinishRefusal::None;
}

}  // namespace remake::core
