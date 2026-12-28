// Two Digimon that become one (invented, after Cyber Sleuth's DNA: docs/desenho-remake-fusao.md): a short list of pairs,
// both of one stage, each with a form of the next.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "farm.hpp"
#include "growth_data.hpp"

namespace remake::core {

inline constexpr uint32_t kBondToFuse = 50;

struct Fusion {
    std::string a, b, to;
};

// The layer's text (fusions.schema.json). A pair is left out when `species` lacks one of the three; nullopt and `error`
// when the text is wrong, a pair repeats (in either order), joins a species to itself, or the stages do not follow.
std::optional<std::vector<Fusion>> load_fusions(std::string_view text, const SpeciesTable& species, std::string& error);
// The same with the compiled-in remake/data/remake/fusions.json.
std::optional<std::vector<Fusion>> load_fusions(const SpeciesTable& species, std::string& error);

// An art pack's recipes (pack.hpp), put after those of `into`. The first recipe of a pair stays: the later ones are in
// `repeated` ("koromon + tokomon"). One that no farm could use (a species the game lacks, eggs, stages that do not
// follow, a species with itself, a form without battle data, which could never fight) is left out and told in `problems` ("koromon + botamon: the stages do not follow").
struct PackFusions {
    std::vector<std::string> problems, repeated;
};
PackFusions add_fusions(std::vector<Fusion>& into, const std::vector<Fusion>& more, const SpeciesTable& species);

// In the order they are told.
enum class FusionRefusal { None, NoSuchDigimon, NoPair, Unwell, LowBond, RankTooLow, NoRoom };
FusionRefusal can_fuse(const Farm&, uint32_t keep, uint32_t join, const std::vector<Fusion>&, const GrowthData&);

struct FusionResult {
    FusionRefusal refusal = FusionRefusal::None;
    uint32_t digimon = 0;  // where the one that stays is now
    std::vector<Event> events;
};
// `keep` takes the new form where it lives, with the best of both, and `join` leaves the farm.
FusionResult fuse(Farm&, uint32_t keep, uint32_t join, const std::vector<Fusion>&, const GrowthData&);

}  // namespace remake::core
