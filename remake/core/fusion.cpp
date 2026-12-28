#include "fusion.hpp"

#include <algorithm>

#include "data_files.hpp"
#include "evolution.hpp"
#include "mail.hpp"
#include "schema.hpp"

namespace remake::core {

namespace {

const Fusion* pair_of(const std::vector<Fusion>& fusions, const std::string& x, const std::string& y) {
    for (const Fusion& f : fusions)
        if ((f.a == x && f.b == y) || (f.a == y && f.b == x)) return &f;
    return nullptr;
}

}  // namespace

std::optional<std::vector<Fusion>> load_fusions(std::string_view text, const SpeciesTable& species, std::string& error) {
    const auto layer = read_layer(text, "fusions", "fusions", error);
    if (!layer) return std::nullopt;
    std::vector<Fusion> out;
    const auto& items = layer->find("fusions")->items();
    for (size_t i = 0; i < items.size(); i++) {
        const auto id = [&](const char* field) { return species.resolve(items[i].find(field)->as_string()); };
        const Fusion f{id("a"), id("b"), id("to")};
        const std::string where = "fusions: fusions[" + std::to_string(i) + "]: ";
        if (f.a == f.b || pair_of(out, f.a, f.b)) {
            error = where + (f.a == f.b ? "a species with itself" : "the pair repeats");
            return std::nullopt;
        }
        const Species *a = species.find(f.a), *b = species.find(f.b), *to = species.find(f.to);
        if (!a || !b || !to) continue;
        if (a->stage != b->stage || to->stage != a->stage + 1) {
            error = where + "the stages do not follow";
            return std::nullopt;
        }
        out.push_back(f);
    }
    return out;
}

std::optional<std::vector<Fusion>> load_fusions(const SpeciesTable& species, std::string& error) {
    return load_fusions(data_file("remake/fusions.json"), species, error);
}

PackFusions add_fusions(std::vector<Fusion>& into, const std::vector<Fusion>& more, const SpeciesTable& species) {
    PackFusions out;
    for (const Fusion& told : more) {
        const Fusion f{species.resolve(told.a), species.resolve(told.b), species.resolve(told.to)};
        const std::string pair = told.a + " + " + told.b;
        const Species* found[] = {species.find(f.a), species.find(f.b), species.find(f.to)};
        const std::string* ids[] = {&told.a, &told.b, &told.to};
        std::string why;
        for (int k = 2; k >= 0; k--)
            if (!found[k]) why = "the game has no species " + *ids[k];
        if (why.empty() && f.a == f.b) why = "a species with itself";
        if (why.empty() && (found[0]->stage == 0 || found[0]->stage != found[1]->stage || found[2]->stage != found[0]->stage + 1))
            why = "the stages do not follow";
        if (why.empty() && !found[2]->battle) why = told.to + " has no battle data";
        if (!why.empty())
            out.problems.push_back(pair + ": " + why);
        else if (pair_of(into, f.a, f.b))
            out.repeated.push_back(pair);
        else
            into.push_back(f);
    }
    return out;
}

FusionRefusal can_fuse(const Farm& f, uint32_t keep, uint32_t join, const std::vector<Fusion>& fusions, const GrowthData& g) {
    if (keep == join || keep >= f.digimon.size() || join >= f.digimon.size()) return FusionRefusal::NoSuchDigimon;
    const Digimon &a = f.digimon[keep], &b = f.digimon[join];
    const Fusion* pair = pair_of(fusions, a.species, b.species);
    const Species* to = pair ? g.species().find(pair->to) : nullptr;
    if (!to) return FusionRefusal::NoPair;
    for (const Digimon* d : {&a, &b})
        if (d->injured || d->sick || d->near_death || d->resting) return FusionRefusal::Unwell;
    if (std::min(a.bond, b.bond) < kBondToFuse) return FusionRefusal::LowBond;
    const auto& ranks = g.rules().ranks;
    if (!ranks.empty() && to->stage > ranks[std::min<size_t>(f.rank, ranks.size() - 1)].max_stage)
        return FusionRefusal::RankTooLow;
    uint64_t taken = capacity_taken(f, g) + to->size;
    for (const Digimon* d : {&a, &b})
        if (const Species* s = g.species_for(d->species, d->stage)) taken -= s->size;
    return taken > capacity_of(f, g) ? FusionRefusal::NoRoom : FusionRefusal::None;
}

FusionResult fuse(Farm& f, uint32_t keep, uint32_t join, const std::vector<Fusion>& fusions, const GrowthData& g) {
    FusionResult out;
    out.refusal = can_fuse(f, keep, join, fusions, g);
    if (out.refusal != FusionRefusal::None) return out;
    const Digimon other = f.digimon[join];
    const std::string to = pair_of(fusions, f.digimon[keep].species, other.species)->to;
    remove_digimon(f, join);
    out.digimon = keep > join ? keep - 1 : keep;
    Digimon& d = f.digimon[out.digimon];
    take_best(d, other, g);
    for (size_t k = 0; k < d.affinity.size(); k++) d.affinity[k] = std::max(d.affinity[k], other.affinity[k]);
    d.generation = std::max(d.generation, other.generation);
    d.fierce = std::max(d.fierce, other.fierce);
    d.gentle = std::max(d.gentle, other.gentle);
    d.bond = (d.bond + other.bond) / 2;
    if (!d.legacy_sp) d.legacy_sp = other.sp[0] ? other.sp[0] : other.sp[1];
    evolve(f, out.digimon, to, g, out.events, true);
    return out;
}

}  // namespace remake::core
