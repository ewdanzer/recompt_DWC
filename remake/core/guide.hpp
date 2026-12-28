// The evolution guide's view (docs/desenho-remake-ciclo-treino.md, "Guia", in the spirit of Cyber Sleuth): the cards
// of a species' paths, with what the farm has seen and walked revealing names and numbers.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "calendar.hpp"
#include "farm.hpp"
#include "fusion.hpp"
#include "growth_data.hpp"

namespace remake::core {

struct RequirementView {
    Requirement::Kind kind = Requirement::Affinity;
    Category what = Category::Virus;
    std::optional<int32_t> value;  // nullopt: "??" (the path not walked on this farm and the requirement not met)
    int64_t current = 0;           // the Digimon's value (0 without one)
    bool met = false;
};

struct PathView {
    std::string to;
    bool seen = false;      // the target's name and sprite show; else a silhouette and "???"
    bool is_default = false;
    bool pulled = false;    // its personality eases it: the requirements are the eased ones
    bool taken = false;     // some Digimon of this farm walked it
    std::optional<uint32_t> needs_rank;  // the lowest rank whose stage reaches the target, when the farm's does not
    std::vector<RequirementView> requirements;
};

struct GuideView {
    std::string species;
    std::optional<Clock> deadline;  // deadline_at, for the Digimon's own species
    std::vector<PathView> paths;    // in the order they are tried, the defaults last
};

// The cards of `species`, with the values of farm.digimon[digimon] or, with nullopt, zeros (a seen species looked
// at from the guide).
GuideView guide_view(const Farm&, std::optional<uint32_t> digimon, std::string_view species, const GrowthData&);

// The Database (docs/desenho-remake-database.md): in the table's order, every species a farm can have (from Baby I on,
// with an evolution or a fusion into it) and any other this one has had.
struct AlbumEntry {
    const Species* species = nullptr;  // of the GrowthData's table
    bool seen = false;
    uint32_t paths = 0, taken = 0;  // the evolutions from it, and those walked on this farm
};
std::vector<AlbumEntry> album(const Farm&, const std::vector<Fusion>&, const GrowthData&);

// The Database's prizes, in bits: for 10, 25, 50, 100 and 150 species seen, and for all `total` of them. One after the
// other, each once a farm.
struct AlbumPrize {
    uint32_t seen = 0;  // what it asks for
    uint32_t money = 0;
};
std::optional<AlbumPrize> next_prize(const Farm&, uint32_t total);  // nullopt: all taken
uint32_t claim_prize(Farm&, uint32_t seen, uint32_t total);  // the bits it gave, 0: not yet

}  // namespace remake::core
