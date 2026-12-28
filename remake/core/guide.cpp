#include "guide.hpp"

#include <algorithm>
#include <array>
#include <set>

#include "evolution.hpp"
#include "personality.hpp"

namespace remake::core {

void Guide::see(const std::string& species) {
    if (std::find(seen.begin(), seen.end(), species) == seen.end()) seen.push_back(species);
}

void Guide::take(const std::string& from, const std::string& to) {
    const auto path = std::make_pair(from, to);
    if (std::find(paths.begin(), paths.end(), path) == paths.end()) paths.push_back(path);
}

namespace {

int64_t current_value(const Digimon& d, const Requirement& r) {
    switch (r.kind) {
        case Requirement::Affinity: return d.affinity[size_t(r.what)];
        case Requirement::Battles: return d.battles;
        case Requirement::WinRate: return d.battles ? int64_t(d.wins) * 100 / d.battles : 0;
        case Requirement::EggReturns: return d.generation;
        case Requirement::CareMistakesMax:
        case Requirement::CareMistakesMin: return d.care_mistakes;
        case Requirement::Stat:
            switch (r.what) {
                case Category::Hp: return d.max_hp;
                case Category::Tp: return d.max_tp;
                case Category::Attack: return d.attack;
                case Category::Defense: return d.defense;
                case Category::Wisdom: return d.wisdom;
                default: return d.speed;
            }
    }
    return 0;
}

}  // namespace

GuideView guide_view(const Farm& f, std::optional<uint32_t> digimon, std::string_view species, const GrowthData& g) {
    GuideView v;
    v.species = std::string(species);
    const bool own = digimon && *digimon < f.digimon.size();
    const Digimon values = own ? f.digimon[*digimon] : Digimon{};
    if (own && values.species == species) v.deadline = deadline_at(f, *digimon, g.species());
    std::vector<const Evolution*> candidates = g.candidates(species);
    std::stable_partition(candidates.begin(), candidates.end(), [](const Evolution* e) { return !e->is_default; });
    const auto& ranks = g.rules().ranks;
    for (const Evolution* e : candidates) {
        PathView p;
        p.to = e->to;
        p.is_default = e->is_default;
        p.seen = std::find(f.guide.seen.begin(), f.guide.seen.end(), e->to) != f.guide.seen.end();
        p.taken = std::find(f.guide.paths.begin(), f.guide.paths.end(), std::make_pair(v.species, e->to)) !=
                  f.guide.paths.end();
        const Species* target = g.species().find(e->to);
        if (target && !ranks.empty()) {
            const Rank& rank = ranks[std::min<size_t>(f.rank, ranks.size() - 1)];
            if (target->stage > rank.max_stage) {
                uint32_t need = uint32_t(ranks.size() - 1);
                for (size_t r = 0; r < ranks.size(); r++)
                    if (ranks[r].max_stage >= target->stage) {
                        need = uint32_t(r);
                        break;
                    }
                p.needs_rank = need;
            }
        }
        p.pulled = target && values.species == species && pulled(values, *e, *target);
        for (const Requirement& full : e->requirements) {
            const bool in_full = meets(values, full);
            const Requirement r = p.pulled && (p.seen || !in_full) ? eased(full) : full;
            RequirementView line;
            line.kind = r.kind;
            line.what = r.what;
            line.current = current_value(values, r);
            line.met = meets(values, r);
            // an unseen form keeps the eased number to itself: it would tell its attribute
            if (p.taken || (line.met && (p.seen || in_full))) line.value = r.value;
            p.requirements.push_back(line);
        }
        v.paths.push_back(std::move(p));
    }
    return v;
}

std::vector<AlbumEntry> album(const Farm& f, const std::vector<Fusion>& fusions, const GrowthData& g) {
    std::set<std::string_view> reached;
    for (const Species& s : g.species().all())
        for (const Evolution* e : g.candidates(s.id)) reached.insert(e->to);
    for (const Fusion& x : fusions) reached.insert(x.to);
    std::vector<AlbumEntry> out;
    for (const Species& s : g.species().all()) {
        AlbumEntry e;
        e.species = &s;
        e.seen = std::find(f.guide.seen.begin(), f.guide.seen.end(), s.id) != f.guide.seen.end();
        if (s.stage == 0 || (s.stage > 1 && !e.seen && !reached.count(s.id))) continue;
        for (const Evolution* path : g.candidates(s.id)) {
            e.paths++;
            e.taken += std::find(f.guide.paths.begin(), f.guide.paths.end(), std::make_pair(s.id, path->to)) !=
                       f.guide.paths.end();
        }
        out.push_back(e);
    }
    return out;
}

namespace {

constexpr std::array<AlbumPrize, 5> kPrizes = {{{10, 2000}, {25, 5000}, {50, 15000}, {100, 50000}, {150, 100000}}};
constexpr uint32_t kWholePrize = 300000;  // the championship's
constexpr uint64_t kMoneyTop = 2147483647;

// The first prize not taken that a Database of `total` species can give; kPrizes.size() is the whole one's.
size_t prize_at(const Farm& f, uint32_t total) {
    size_t i = f.guide.prizes;
    while (i < kPrizes.size() && kPrizes[i].seen >= total) i++;
    return i;
}

}  // namespace

std::optional<AlbumPrize> next_prize(const Farm& f, uint32_t total) {
    const size_t i = prize_at(f, total);
    if (total == 0 || i > kPrizes.size()) return std::nullopt;
    return i < kPrizes.size() ? kPrizes[i] : AlbumPrize{total, kWholePrize};
}

uint32_t claim_prize(Farm& f, uint32_t seen, uint32_t total) {
    const std::optional<AlbumPrize> p = next_prize(f, total);
    if (!p || seen < p->seen) return 0;
    f.guide.prizes = uint32_t(prize_at(f, total)) + 1;
    f.money = uint32_t(std::min(uint64_t(f.money) + p->money, kMoneyTop));
    return p->money;
}

}  // namespace remake::core
