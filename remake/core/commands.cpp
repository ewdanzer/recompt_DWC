// The care commands of the status sheet (docs/rom-facts.md, "Cuidado na base"): checks first, then the change.
#include <algorithm>

#include "farm.hpp"

namespace remake::core {

namespace {

constexpr uint32_t kPortion = 4;  // points of satiety in one portion of food

}  // namespace

CommandResult Farm::feed(uint32_t index) {
    if (index >= digimon.size()) return CommandResult{Refusal::NoSuchDigimon, {}};
    if (stock.food == 0) return CommandResult{Refusal::NoFood, {}};
    Digimon& d = digimon[index];
    if (d.satiety >= d.care.max_satiety) return CommandResult{Refusal::Full, {}};  // species entry +0x1C
    stock.food--;
    d.food_on_floor += kPortion;
    if (!d.eating) start_meal(d);
    return CommandResult{};
}

CommandResult Farm::clean(uint32_t index) {
    if (index >= digimon.size()) return CommandResult{Refusal::NoSuchDigimon, {}};
    const auto mine = [&](const Waste& w) { return w.digimon == int32_t(index); };
    if (std::none_of(waste.begin(), waste.end(), mine)) return CommandResult{Refusal::NothingToClean, {}};
    waste.erase(std::remove_if(waste.begin(), waste.end(), mine), waste.end());
    return CommandResult{Refusal::None, {Event{EventKind::Cleaned, int32_t(index), clock.minutes}}};
}

}  // namespace remake::core
