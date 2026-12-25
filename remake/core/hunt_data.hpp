// The hunt's tables (docs/desenho-remake-caca.md, "Como fica"): the original's gates and who lives in each, from the
// base layer remake-extract writes from the player's ROM, with the remake's own numbers (each gate's longitude) from
// remake/data/remake/hunt.json.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "species.hpp"

namespace remake::core {

// How a gate opens (ov008:0x02114A58): always, a rank at least `value`, the title of index `value` won, a password.
enum class Unlock : uint8_t { Always, Rank, Title, Password };

struct WildEntry {
    std::string species;
    uint32_t weight = 0;  // 1..7: the chance and the most copies (ov000:0x021216A4)
    bool operator==(const WildEntry&) const = default;
};
struct WildList {
    uint32_t count = 0;  // how many Digimon the gate creates, before the herds
    std::vector<WildEntry> entries;
    bool operator==(const WildList&) const = default;
};
struct Gate {
    std::string id, name, description, terrain;
    std::string title;  // the title's id when unlock is Title
    uint32_t index = 0, fee = 0, icon = 0, value = 0;
    uint32_t longitude = 0;  // thousandths of a turn (invented: docs/desenho-remake-caca.md, "A noite")
    Unlock unlock = Unlock::Always;
    std::array<std::array<WildList, 4>, 2> lists;  // [night][season]
};
class HuntData {
public:
    // The base layer (hunt.schema.json) and the remake's numbers (hunt_rules.schema.json), joined by the gate's index.
    // Every species named is one of `species`; every gate has a longitude; a gate that opens by title names it.
    // nullopt and `error` with the layer and the path ("base hunt: gates[1].lists.day[0].entries[0].species: unknown
    // species ghostmon") when anything fails; an empty base is refused ("base hunt: empty").
    static std::optional<HuntData> load(std::string_view base, std::string_view rules, const SpeciesTable& species,
                                        std::string& error);
    // The same with the compiled-in remake/data/remake/hunt.json.
    static std::optional<HuntData> load(std::string_view base, const SpeciesTable& species, std::string& error);

    const std::vector<Gate>& gates() const { return gates_; }
    const Gate* gate(std::string_view id) const;

private:
    std::vector<Gate> gates_;
};

}  // namespace remake::core
