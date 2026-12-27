// Evolution, the end of the cycle and hatching (docs/desenho-remake-ciclo-treino.md, "Evolução" and "Fim do ciclo";
// docs/rom-facts.md, "Evolução"). Every function takes the growth data, which carries the species table.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "calendar.hpp"
#include "farm.hpp"
#include "growth_data.hpp"

namespace remake::core {

inline constexpr uint32_t kLastCheck = 21 * 60 + 30;  // no evolution check after 21:30 (ov018:0x0211E698)
inline constexpr uint32_t kBondToExtend = 50;
inline constexpr uint32_t kLegacyTop = 250;  // of 1000: the egg gets a quarter of the place in the range (invented)
inline constexpr uint32_t kMaxGeneration = 100, kLastEgg = 7;

bool meets(const Digimon&, const Requirement&);  // a win rate with no battles is 0

enum class CheckMode { Early, Deadline };  // the morning check (no defaults) and the one at the deadline

// The decision of ov018:0x0211A288, simplified as the design says: the first candidate met wins (defaults only at
// the deadline; a target the table lacks is skipped). A target past the rank's stage extends the deadline once (in
// the early check, or with bond 50 at the deadline), else at the deadline the Digimon is lost; a target that does
// not fit the farm's capacity is Blocked; no target at the deadline extends once with bond 50, else Lose. An
// extension needs a next deadline above the current one.
struct Decision {
    enum What { None, Evolve, Blocked, Extend, Lose } what = None;
    std::string to;  // Evolve, Blocked
};
Decision decide(const Farm&, uint32_t digimon, CheckMode, const GrowthData&);

// The new form: each stat and AP keeps its place in the range (clamped to it), max HP down to a multiple of 10; HP
// and TP keep their fraction; satiety stays up to the new maximum; the stage and waste clocks, battles, wins, care
// mistakes and the extension start over; the next hunger drop is kHungerAfterMeal away. The guide records the
// species and the path. Evolved event.
// `fused` (fusion.hpp): no path was walked, the guide records only the species.
void evolve(Farm&, uint32_t digimon, const std::string& to, const GrowthData&, std::vector<Event>&, bool fused = false);
// Raises each stat and AP of `d` to the place `other`'s has in its own species' range, when that is better, and fills
// its HP and TP (fusion.hpp).
void take_best(Digimon& d, const Digimon& other, const GrowthData&);
// Back to an egg in place: the egg of index min(generation + 1, 7) (else the first egg of the table, else its own
// species), generation + 1 up to 100, the legacy (docs/desenho-remake-heranca.md) and
// everything else 0, hatching at the next 07:00. Lost event.
void lose(Farm&, uint32_t digimon, const GrowthData&, std::vector<Event>&);

// The first minute the deadline check would fire, simulating the ticks from the farm's clock (a minute already past
// it is the farm's own); nullopt for an egg, an unknown species or no deadline.
std::optional<Clock> deadline_at(const Farm&, uint32_t digimon, const SpeciesTable&);

// The growth rules of one played minute, after the care (Farm::step): at 07:00 eggs hatch and the early check runs;
// then each Digimon past its deadline (until 21:30) is decided. A Blocked at the deadline is told once an hour.
void grow_minute(Farm&, const GrowthData&, bool day_started, std::vector<Event>&);
// The early check, at most once a day (Farm::early_check_day), from 07:00 to 21:30.
void early_check(Farm&, const GrowthData&, std::vector<Event>&);

// The farm's capacity in use: the sum of each Digimon's species size (species_for), the count the evolution's block
// by capacity makes. capacity_of: the rank's capacity (growth_rules ranks), no limit when the rules have no ranks.
uint64_t capacity_taken(const Farm&, const GrowthData&);
uint32_t capacity_of(const Farm&, const GrowthData&);

}  // namespace remake::core
