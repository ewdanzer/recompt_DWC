// The care commands of the status sheet (docs/rom-facts.md, "Cuidado na base"): checks first, then the change.
#include <algorithm>

#include "farm.hpp"
#include "health.hpp"

namespace remake::core {

namespace {

constexpr uint32_t kPortion = 4;  // points of satiety in one portion of food

CommandResult put_down(Farm& f, uint32_t index, uint32_t& left, Refusal none_left, bool protein) {
    if (index >= f.digimon.size()) return CommandResult{Refusal::NoSuchDigimon, {}};
    if (left == 0) return CommandResult{none_left, {}};
    Digimon& d = f.digimon[index];
    if (d.satiety >= d.care.max_satiety) return CommandResult{Refusal::Full, {}};  // species entry +0x1C
    if (rotten(d)) return CommandResult{Refusal::Rotten, {}};  // invented: docs/desenho-remake-cuidado-completo.md
    left--;
    d.food_on_floor += kPortion;
    d.food_age = 0;  // invented (same doc): what is left of the last portion is eaten first and goes with the new one
    if (protein) d.protein_on_floor += kPortion;
    if (!d.eating) start_meal(d);
    return CommandResult{};
}

}  // namespace

CommandResult Farm::feed(uint32_t index) { return put_down(*this, index, stock.food, Refusal::NoFood, false); }

CommandResult Farm::feed_protein(uint32_t index) {
    return put_down(*this, index, stock.protein, Refusal::NoItem, true);
}

CommandResult Farm::clean(uint32_t index) {
    if (index >= digimon.size()) return CommandResult{Refusal::NoSuchDigimon, {}};
    // the whole cage at once: invented, docs/desenho-remake-fazenda.md, "Regras"
    CommandResult out = clean_cage(std::string(digimon[index].home));
    for (Event& e : out.events) e.digimon = int32_t(index);
    return out;
}

CommandResult Farm::clean_cage(const std::string& cage) {
    size_t gone = std::erase_if(waste, [&](const Waste& w) { return w.cage == cage; });
    for (Digimon& d : digimon)
        if (d.home == cage && rotten(d)) {  // the same tool takes the food gone bad (ov018)
            drop_food(d);
            gone++;
        }
    if (gone == 0) return CommandResult{Refusal::NothingToClean, {}};
    return CommandResult{Refusal::None, {Event{EventKind::Cleaned, -1, clock.minutes}}};
}

}  // namespace remake::core
