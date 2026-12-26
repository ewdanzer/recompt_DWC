#include "battle_data.hpp"

#include <algorithm>

#include "json.hpp"
#include "schema.hpp"

namespace remake::core {

namespace {

constexpr std::array<std::string_view, 3> kStrategyIds = {"normal", "special", "support"};
constexpr std::array<std::string_view, 6> kElementIds = {"none", "heat", "cold", "light", "darkness", "thunder"};
constexpr std::array<std::string_view, 4> kClassIds = {"physical", "special", "support", "none"};
constexpr std::array<std::string_view, 3> kAreaIds = {"single", "radius", "all"};
constexpr std::array<std::string_view, 5> kEffectIds = {"heal", "revive", "buff", "provoke", "refresh"};
constexpr std::array<std::string_view, 5> kApIds = {"heat", "cold", "thunder", "light", "darkness"};
constexpr size_t kSupportCount = 30, kGroups = 5;

// The position of `id` in `ids`; the schema has already checked it is one of them.
template <size_t N>
size_t position(const std::array<std::string_view, N>& ids, const std::string& id) {
    return size_t(std::find(ids.begin(), ids.end(), id) - ids.begin());
}

uint32_t u32(const json::Value& object, std::string_view key) { return uint32_t(object.find(key)->as_int()); }

template <size_t N>
void read_array(const json::Value& list, std::array<uint32_t, N>& out) {
    const auto& items = list.items();
    for (size_t i = 0; i < N && i < items.size(); i++) out[i] = uint32_t(items[i].as_int());
}

Move move_from(const json::Value& m) {
    Move out;
    out.id = m.find("id")->as_string();
    out.name = m.find("name")->as_string();
    out.index = u32(m, "index");
    out.kind = u32(m, "kind");
    out.power = u32(m, "power");
    out.tp_cost = u32(m, "tp_cost");
    out.status = u32(m, "status");
    out.cls = MoveClass(position(kClassIds, m.find("class")->as_string()));
    out.element = Element(position(kElementIds, m.find("element")->as_string()));
    if (const auto* v = m.find("slot")) out.slot = uint32_t(v->as_int());
    if (const auto* v = m.find("target")) {
        const std::string& t = v->as_string();
        out.target = t == "self" ? Target::Self : t == "ally" ? Target::Ally : Target::Allies;
    }
    if (const auto* v = m.find("range")) out.range = int32_t(v->as_int());
    if (const auto* a = m.find("area")) {
        out.area.kind = Area::Kind(position(kAreaIds, a->find("kind")->as_string()));
        out.area.radius = int32_t(a->find("radius")->as_int());
    }
    if (const auto* e = m.find("effect")) {
        out.effect.kind = SupportEffect::Kind(position(kEffectIds, e->find("kind")->as_string()) + 1);
        out.effect.amount = int32_t(e->find("amount")->as_int());
        out.effect.buff = u32(*e, "buff");
        out.effect.ticks = u32(*e, "ticks");
        out.effect.all = e->find("all")->as_bool();
    }
    return out;
}

// A team member; its species must be known and have battle data.
std::optional<TeamMember> member_from(const json::Value& m, const SpeciesTable& species, const std::string& where,
                                      std::string& error) {
    TeamMember out;
    const std::string& id = m.find("species")->as_string();
    const Species* s = species.find(id);
    if (!s) {
        error = where + ".species: unknown species " + id;
        return std::nullopt;
    }
    if (!s->battle) {
        error = where + ".species: " + s->id + " has no battle data";
        return std::nullopt;
    }
    out.species = s->id;
    out.hp = u32(m, "hp");
    out.tp = u32(m, "tp");
    out.attack = u32(m, "attack");
    out.defense = u32(m, "defense");
    out.wisdom = u32(m, "wisdom");
    out.speed = u32(m, "speed");
    const json::Value* ap = m.find("ap");
    for (size_t k = 0; k < kApIds.size(); k++) out.ap[k] = int32_t(ap->find(kApIds[k])->as_int());
    read_array(*m.find("sp"), out.sp);
    out.strategy = Strategy(position(kStrategyIds, m.find("strategy")->as_string()));
    if (const auto* v = m.find("nature")) out.nature = uint32_t(v->as_int());
    return out;
}

bool load_battle(BattleTables& t, std::vector<Move>& moves,
                 std::map<std::string, size_t, std::less<>>& move_at, std::array<std::optional<size_t>, 30>& support,
                 std::array<std::string, 30>& support_names, const json::Value& v, const SpeciesTable& species,
                 std::string& error) {
    const auto& levels = v.find("levels")->items();
    for (size_t r = 0; r < t.levels.size() && r < levels.size(); r++)
        t.levels[r] = {u32(levels[r], "attack"), u32(levels[r], "ap"), u32(levels[r], "defense")};
    read_array(*v.find("crit"), t.crit);
    const json::Value* fields = v.find("fields");
    t.fields = u32(*fields, "count");
    const auto& rows = fields->find("by_type")->items();
    for (size_t i = 0; i < rows.size(); i++) {
        if (rows[i].items().size() != t.fields) {
            error = "battle: fields.by_type[" + std::to_string(i) + "]: " + std::to_string(rows[i].items().size()) +
                    " columns, not " + std::to_string(t.fields);
            return false;
        }
        std::vector<int32_t> row;
        for (const auto& c : rows[i].items()) row.push_back(int32_t(c.as_int()));
        t.field_by_type.push_back(std::move(row));
    }
    const json::Value* status = v.find("status_chance");
    read_array(*status->find("normal"), t.status_chance);
    read_array(*status->find("alt"), t.status_chance_alt);
    read_array(*v.find("status_ticks"), t.status_ticks);
    const json::Value* strategies = v.find("strategies");
    for (size_t s = 0; s < kStrategies; s++) {
        const json::Value* row = strategies->find(kStrategyIds[s]);
        read_array(*row->find("weights"), t.strategies[s].weights);
        read_array(*row->find("tp_budget"), t.strategies[s].tp_budget);
        read_array(*row->find("walk"), t.strategies[s].walk);
    }
    const auto& rage = v.find("nature_rage")->items();
    for (size_t n = 0; n < t.nature_rage.size() && n < rage.size(); n++)
        if (rage[n].type() == json::Value::Type::Int) t.nature_rage[n] = uint32_t(rage[n].as_int());

    for (const auto& m : v.find("moves")->items()) {
        Move move = move_from(m);
        if (move_at.count(move.id)) {
            error = "battle: duplicate id " + move.id;
            return false;
        }
        move_at[move.id] = moves.size();
        moves.push_back(std::move(move));
    }
    const auto& sps = v.find("support")->items();
    for (size_t i = 0; i < sps.size() && i < kSupportCount; i++) {
        const std::string where = "battle: support[" + std::to_string(i) + "]";
        if (u32(sps[i], "index") != i) {
            error = where + ".index: " + std::to_string(u32(sps[i], "index"));
            return false;
        }
        support_names[i] = sps[i].find("name")->as_string();
        const json::Value* m = sps[i].find("move");
        if (m->type() != json::Value::Type::String) continue;
        const auto it = move_at.find(m->as_string());
        if (it == move_at.end()) {
            error = where + ".move: unknown move " + m->as_string();
            return false;
        }
        support[i] = it->second;
    }
    for (const Species& s : species.all()) {
        if (!s.battle) continue;
        for (const std::string& m : s.battle->moves)
            if (!move_at.count(m)) {
                error = "battle: species " + s.id + ": unknown move " + m;
                return false;
            }
        if (s.battle->type >= t.field_by_type.size()) {
            error = "battle: species " + s.id + ": type " + std::to_string(s.battle->type) +
                    " has no row in fields.by_type";
            return false;
        }
    }
    return true;
}

}  // namespace

std::optional<BattleData> BattleData::load(std::string_view battle, std::string_view titles,
                                           const SpeciesTable& species, std::string& error) {
    BattleData d;
    d.species_ = species;
    if (battle.empty() && titles.empty()) return d;
    if (titles.empty()) {
        error = "titles: empty while battle is not";
        return std::nullopt;
    }
    if (battle.empty()) {
        error = "battle: empty while titles is not";
        return std::nullopt;
    }
    const auto b = read_layer(battle, "battle", "battle", error);
    if (!b || !load_battle(d.tables_, d.moves_, d.move_at_, d.support_move_, d.support_names_, *b, species, error))
        return std::nullopt;
    const auto t = read_layer(titles, "titles", "titles", error);
    if (!t) return std::nullopt;

    const auto& list = t->find("titles")->items();
    for (size_t i = 0; i < list.size(); i++) {
        const json::Value& e = list[i];
        const std::string where = "titles: titles[" + std::to_string(i) + "]";
        Title title;
        title.id = e.find("id")->as_string();
        title.name = e.find("name")->as_string();
        if (const auto* r = e.find("rule")) title.rule = r->as_string();
        title.index = u32(e, "index");
        title.group = u32(e, "group");
        title.season = u32(e, "season");
        title.day = u32(e, "day");
        title.start_minute = u32(e, "start_minute");
        title.end_minute = u32(e, "end_minute");
        title.team_size = u32(e, "team_size");
        title.opponents = u32(e, "opponents");
        title.min_stage = u32(e, "min_stage");
        title.max_stage = u32(e, "max_stage");
        title.field = u32(e, "field");
        title.fee = u32(e, "fee");
        title.prize = u32(e, "prize");
        title.kind = u32(e, "kind");
        if (const auto* r = e.find("rounds")) title.rounds = uint32_t(r->as_int());
        if (d.title_at_.count(title.id)) {
            error = "titles: duplicate id " + title.id;
            return std::nullopt;
        }
        if (title.min_stage > title.max_stage) {
            error = where + ": min_stage " + std::to_string(title.min_stage) + " past max_stage " +
                    std::to_string(title.max_stage);
            return std::nullopt;
        }
        if (title.start_minute >= title.end_minute) {
            error = where + ": start_minute " + std::to_string(title.start_minute) + " not before end_minute " +
                    std::to_string(title.end_minute);
            return std::nullopt;
        }
        const auto& team = e.find("team")->items();
        for (size_t k = 0; k < team.size(); k++) {
            auto m = member_from(team[k], species, where + ".team[" + std::to_string(k) + "]", error);
            if (!m) return std::nullopt;
            title.team.push_back(std::move(*m));
        }
        d.title_at_[title.id] = d.titles_.size();
        d.titles_.push_back(std::move(title));
    }

    if (const json::Value* events = t->find("events")) {
        const auto& list = events->items();
        for (size_t i = 0; i < list.size(); i++) {
            const json::Value& e = list[i];
            const std::string where = "titles: events[" + std::to_string(i) + "]";
            EventData event;
            event.id = e.find("id")->as_string();
            event.name = e.find("name")->as_string();
            if (const auto* r = e.find("rule")) event.rule = r->as_string();
            event.index = u32(e, "index");
            event.prize = u32(e, "prize");
            event.field = u32(e, "field");
            event.kind = u32(e, "kind");
            event.team_size = u32(e, "team_size");
            if (d.title_at_.count(event.id) || d.event_at_.count(event.id)) {
                error = "titles: duplicate id " + event.id;
                return std::nullopt;
            }
            const auto& rounds = e.find("rounds")->items();
            for (size_t r = 0; r < rounds.size(); r++) {
                const auto& teams = rounds[r].find("teams")->items();
                std::vector<EventTeam> round;
                for (size_t k = 0; k < teams.size(); k++) {
                    const std::string at = where + ".rounds[" + std::to_string(r) + "].teams[" + std::to_string(k) + "]";
                    EventTeam team;
                    team.name = teams[k].find("name")->as_string();
                    const auto& members = teams[k].find("team")->items();
                    for (size_t m = 0; m < members.size(); m++) {
                        auto member = member_from(members[m], species, at + ".team[" + std::to_string(m) + "]", error);
                        if (!member) return std::nullopt;
                        team.team.push_back(std::move(*member));
                    }
                    round.push_back(std::move(team));
                }
                event.rounds.push_back(std::move(round));
            }
            d.event_at_[event.id] = d.events_.size();
            d.events_.push_back(std::move(event));
        }
    }

    if (const json::Value* challenges = t->find("challenges")) {
        const auto& list = challenges->items();
        for (size_t i = 0; i < list.size(); i++) {
            const json::Value& e = list[i];
            Challenge c;
            c.id = e.find("id")->as_string();
            c.name = e.find("name")->as_string();
            if (const auto* r = e.find("rule")) c.rule = r->as_string();
            c.index = u32(e, "index");
            c.prize = u32(e, "prize");
            c.kind = u32(e, "kind");
            if (d.title_at_.count(c.id) || d.event_at_.count(c.id) || d.challenges_.count(c.id)) {
                error = "titles: duplicate id " + c.id;
                return std::nullopt;
            }
            const auto& members = e.find("team")->items();
            for (size_t m = 0; m < members.size(); m++) {
                auto member = member_from(members[m], species,
                                          "titles: challenges[" + std::to_string(i) + "].team[" + std::to_string(m) + "]",
                                          error);
                if (!member) return std::nullopt;
                c.team.push_back(std::move(*member));
            }
            d.challenges_.emplace(c.id, std::move(c));
        }
    }

    const json::Value* free = t->find("free_battle");
    d.free_kind_ = u32(*free, "kind");
    d.free_field_ = u32(*free, "field");
    const auto& models = free->find("models")->items();
    for (size_t i = 0; i < models.size(); i++) {
        const json::Value& e = models[i];
        FreeModel m;
        m.id = e.find("id")->as_string();
        m.name = e.find("name")->as_string();
        m.index = u32(e, "index");
        m.prize = u32(e, "prize");
        m.stars = u32(e, "stars");
        if (d.model_at_.count(m.id)) {
            error = "titles: duplicate id " + m.id;
            return std::nullopt;
        }
        auto member = member_from(*e.find("member"), species,
                                  "titles: free_battle.models[" + std::to_string(i) + "].member", error);
        if (!member) return std::nullopt;
        m.member = std::move(*member);
        d.model_at_[m.id] = d.models_.size();
        d.models_.push_back(std::move(m));
    }
    const auto& bands = free->find("bands")->items();
    for (size_t i = 0; i < bands.size(); i++) {
        const std::string where = "titles: free_battle.bands[" + std::to_string(i) + "]";
        FreeBand band;
        const auto ids = [&](const json::Value& list, const std::string& path, std::vector<std::string>& out) {
            const auto& items = list.items();
            for (size_t k = 0; k < items.size(); k++) {
                if (!d.model_at_.count(items[k].as_string())) {
                    error = path + "[" + std::to_string(k) + "]: unknown model " + items[k].as_string();
                    return false;
                }
                out.push_back(items[k].as_string());
            }
            return true;
        };
        const auto& seasons = bands[i].find("seasons")->items();
        for (size_t s = 0; s < 4 && s < seasons.size(); s++)
            if (!ids(seasons[s], where + ".seasons[" + std::to_string(s) + "]", band.seasons[s])) return std::nullopt;
        if (!ids(*bands[i].find("general"), where + ".general", band.general)) return std::nullopt;
        d.bands_.push_back(std::move(band));
    }

    const auto& steps = t->find("ranks")->find("steps")->items();
    for (size_t i = 0; i < steps.size(); i++) {
        const RankStep step{u32(steps[i], "group"), u32(steps[i], "titles")};
        if (!d.steps_.empty() && step.group < d.steps_.back().group) {
            error = "titles: ranks.steps[" + std::to_string(i) + "].group: goes down";
            return std::nullopt;
        }
        d.steps_.push_back(step);
    }
    d.loaded_ = true;
    return d;
}

const Move* BattleData::move(std::string_view id) const {
    const auto it = move_at_.find(id);
    return it != move_at_.end() ? &moves_[it->second] : nullptr;
}

const Move* BattleData::support(uint32_t sp) const {
    if (sp == 0 || sp >= kSupportCount || !support_move_[sp]) return nullptr;
    return &moves_[*support_move_[sp]];
}

const std::string& BattleData::support_name(uint32_t sp) const {
    static const std::string kNone;
    return sp < kSupportCount ? support_names_[sp] : kNone;
}

const Title* BattleData::title(std::string_view id) const {
    const auto it = title_at_.find(id);
    return it != title_at_.end() ? &titles_[it->second] : nullptr;
}

const EventData* BattleData::event(std::string_view id) const {
    const auto it = event_at_.find(id);
    return it != event_at_.end() ? &events_[it->second] : nullptr;
}

const Challenge* BattleData::challenge(std::string_view id) const {
    const auto it = challenges_.find(id);
    return it != challenges_.end() ? &it->second : nullptr;
}

const FreeModel* BattleData::free_model(std::string_view id) const {
    const auto it = model_at_.find(id);
    return it != model_at_.end() ? &models_[it->second] : nullptr;
}

uint32_t BattleData::free_prize(const std::vector<std::string>& team) const {
    uint32_t total = 0;
    for (const auto& id : team)
        if (const FreeModel* m = free_model(id)) total += m->prize;
    return total;
}

FreeList BattleData::draw_free_list(uint32_t season, Rng& rng) const {
    FreeList out;
    const uint32_t n = uint32_t(bands_.size());
    if (!loaded_ || n == 0) return out;
    season %= 4;
    const uint32_t extra = (n + 1) / 2;  // rng mod 5 with the original's 10 bands
    const uint32_t extra_singles = rng.below(extra), extra_triples = rng.below(extra);
    std::vector<uint32_t> singles, triples;
    for (uint32_t b = 0; b < n; b += 2) {
        singles.push_back(b);
        triples.push_back(b);
    }
    for (uint32_t k = 0; k < extra_singles; k++) singles.push_back(rng.below(n));
    for (uint32_t k = 0; k < extra_triples; k++) triples.push_back(rng.below(n));
    std::sort(singles.begin(), singles.end());
    std::sort(triples.begin(), triples.end());

    // arm9:0x02068678 / 0x02068704: the season's models then the band's general ones, less those in `taken`
    const auto candidates = [&](uint32_t band, const std::vector<std::string>& taken) {
        std::vector<std::string> out_list;
        for (const auto* list : {&bands_[band].seasons[season], &bands_[band].general})
            for (const auto& id : *list)
                if (std::find(taken.begin(), taken.end(), id) == taken.end()) out_list.push_back(id);
        return out_list;
    };
    for (const uint32_t b : singles) {
        const auto c = candidates(b, out.singles);
        if (!c.empty()) out.singles.push_back(c[rng.below(uint32_t(c.size()))]);
    }
    std::vector<std::string> firsts;  // a triple's first member is not drawn again as a first one
    for (const uint32_t b : triples) {
        const auto c = candidates(b, firsts);
        if (c.empty()) continue;
        const std::string first = c[rng.below(uint32_t(c.size()))];
        const uint32_t partner = b + 1 < n ? b + 1 : b > 0 ? b - 1 : b;
        const auto p = candidates(partner, firsts);
        if (p.empty()) continue;
        const std::string second = p[rng.below(uint32_t(p.size()))];
        const std::string third = p[rng.below(uint32_t(p.size()))];
        out.triples.push_back({first, second, third});
        firsts.push_back(first);
    }
    return out;
}

uint32_t BattleData::next_rank(uint32_t rank, const std::array<uint32_t, 5>& won_by_group) const {
    if (rank >= steps_.size()) return rank;
    const RankStep& step = steps_[rank];
    return step.group < kGroups && won_by_group[step.group] >= step.titles ? rank + 1 : rank;
}

}  // namespace remake::core
