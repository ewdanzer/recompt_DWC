// The farm: the calendar, the Digimon and their care, minute by minute (docs/plano-remake-cuidado.md).
#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "calendar.hpp"
#include "digimon.hpp"
#include "growth_data.hpp"

namespace remake::core {

// The battle's (docs/plano-remake-batalha.md, tasks 12 and 13): Fought (outcome 1 won, 0 lost; one per Digimon of the
// player), TitleWon (id: the title), RankUp (outcome: the new rank), Rested and Woke (the infirmary). The events'
// (docs/desenho-remake-campeonato.md): Qualified (outcome: the new classification). The hunt's
// (docs/desenho-remake-caca.md): Caught (digimon: the new one's index; species). The letters'
// (docs/desenho-remake-cartas.md): Letter (outcome: the record that arrived). The health's
// (docs/desenho-remake-cuidado-completo.md): Sick, NearDeath, Recovered (no longer near death), Cured (id: the item;
// outcome 1 it worked, 0 it did not). The machines' (routine.hpp): FeederEmpty, the feeder's round found no food;
// RoutineTrained, after the Trained of a trainer's round. Lost has outcome 1 when it was neglect.
enum class EventKind { DayStarted, Hungry, Soiled, Ate, Cleaned, Trained, Evolved, Blocked, Extended, Lost, Hatched,
                       Fought, TitleWon, RankUp, Rested, Woke, Qualified, Caught, Letter, Sick, NearDeath, Recovered, Cured,
                       FeederEmpty, RoutineTrained };

inline constexpr uint32_t kNightCounters = 540;    // what the night adds to the stage clock and the waste counter
inline constexpr uint32_t kHungerAfterMeal = 360;  // the next drop, in stage-clock units after the last point eaten

// What a training changed, as applied (after the modifiers and the limits).
struct AppliedGain {
    Category category = Category::Virus;
    int32_t amount = 0;
    bool operator==(const AppliedGain&) const = default;
};
struct AppliedEffect {
    EffectKind kind = EffectKind::Satiety;
    int32_t amount = 0;
    bool operator==(const AppliedEffect&) const = default;
};

struct Event {
    EventKind kind;
    int32_t digimon;   // index in Farm::digimon; -1: the whole farm
    uint32_t minutes;  // the clock when it happened
    int32_t outcome = 0;  // Trained: the outcome 0..2, or -1 when the roll fell past the weights (nothing changes)
    std::vector<AppliedGain> gains{};
    std::vector<AppliedEffect> effects{};  // the facility's, then +3 fatigue when it trained hungry
    // Evolved, Blocked: the target; Lost: the egg; Hatched: the Baby I; Blocked by no Baby I to hatch: the egg; Caught:
    // the new one's.
    std::string species{};
    std::string id{};  // TitleWon: the title
    bool operator==(const Event&) const = default;
};

// NotEntered: a battle's end for an entry that can no longer be made (titles.hpp). Resting and NoInfirmary: task 13.
// Rotten: food gone bad on the floor; NotNeeded: not injured, or not sick; NoItem; Busy: eating or being petted.
// LastDigimon: the only one of the farm does not leave it (mail.hpp let_go).
enum class Refusal { None, NoSuchDigimon, NoFood, Full, NothingToClean, NoSuchFacility, NoTraining, IsEgg, Unwell,
                     TooWeak, NotEntered, Resting, NotResting, NoInfirmary, Rotten, NotNeeded, NoItem, Busy, LastDigimon };

enum class Cure { Bandage, Medicine };

// A refused command leaves the farm as it was and has no events.
struct CommandResult {
    Refusal refusal = Refusal::None;
    std::vector<Event> events;
};

// Where a Digimon lives when nothing else was chosen, always on the plot (the original's kind 35).
inline constexpr std::string_view kWaitingRoom = "waiting_room";

// A cage of the farm: its kind (an ID of the facility layer), its upgrade level (cage byte +0x61, 0..2) and whether it
// stands on the plot or is stored (cages.hpp).
struct Facility {
    std::string id;
    uint32_t level = 0;
    bool placed = true;
    bool operator==(const Facility&) const = default;
};

// What the evolution guide reveals (docs/desenho-remake-ciclo-treino.md, "Guia"): the species seen on this farm,
// in the order they came, and the evolutions taken (from, to).
struct Guide {
    std::vector<std::string> seen;
    std::vector<std::pair<std::string, std::string>> paths;
    uint32_t prizes = 0;  // the Database's, taken so far (guide.hpp, next_prize)
    void see(const std::string& species);                      // once (guide.cpp)
    void take(const std::string& from, const std::string& to);  // once
    bool operator==(const Guide&) const = default;
};

// A title won (docs/plano-remake-batalha.md, task 9): its id and the year. The medals are the distinct ids.
struct TitleWin {
    std::string id;
    uint32_t year = 0;
    bool operator==(const TitleWin&) const = default;
};

// A letter in the box (docs/desenho-remake-cartas.md; mail.hpp). The original's entry is 0x1C bytes at state + 0xFB0.
struct Letter {
    uint32_t record = 0, minutes = 0;  // which one (docs/rom-facts.md, "Cartas"); how long it still waits
    bool read = false;
    int32_t digimon = -1;  // an offer's: the one asked for
    uint32_t price = 0;    // an offer's
    std::string challenge{};  // a challenge's battle (titles.json)
    uint32_t field = 0;       // and its field
    std::string species{};    // who found something, for the text
    bool operator==(const Letter&) const = default;
};
struct Mail {
    std::vector<Letter> letters;
    std::vector<uint32_t> told;  // the first-time letters read: they do not come again
    uint32_t tip = 0;            // how many tips have come or been left out (tamer +0xAF8)
    // day_of_year + 32 * year of the last daily letter and of the last title notice
    std::optional<uint32_t> day, title_day;
    bool operator==(const Mail&) const = default;
};

// The levels of the farm's machines, 0 (none) to 3 (routine.hpp).
struct Routine {
    uint32_t feeder = 0, cleaner = 0, trainer = 0;
    std::array<bool, 3> off{};  // turned off by the player, in that order
    bool operator==(const Routine&) const = default;
};

class Farm {
public:
    Clock clock;
    std::vector<Digimon> digimon;
    Stock stock;
    std::vector<Waste> waste;
    uint32_t money = 0;  // carried: no rule of this plan spends or earns it
    std::vector<Facility> facilities;
    uint32_t rank = 0;  // the tamer's rank (state + 4, +0xAF4): it limits the stage and the capacity
    // 0 none, 1 the preliminaries (rank 4), 2 the championship (the qualifiers won), 3 champion (state + 4, +0x4D8;
    // written by new game arm9:0x02067150, the save loader and ov008:0x02114B48, never lowered)
    uint32_t classification = 0;
    uint64_t rng = 0;   // the state of the farm's generator (splitmix64)
    std::optional<uint32_t> early_check_day;  // day_of_year + 32 * year of the last early evolution check
    Guide guide;
    std::vector<TitleWin> titles_won;  // in the order they were won
    // What the shop sold (docs/desenho-remake-loja.md, "Núcleo"): item id -> count, never 0; the care items are in stock.
    std::map<std::string, uint32_t> items;
    std::vector<std::string> kit;  // the items carried on a hunt, at most kKitSlots (shop.hpp), each once
    Mail mail;
    Routine routine;

    // One portion of food (4 points) put down for this Digimon, as the original's food tool: the stock loses 1 at
    // once and the Digimon eats it within step.
    CommandResult feed(uint32_t digimon);
    // The same with a portion of protein: each whole one eaten gives one more of boost and of fatigue (health.cpp).
    // Both are refused, in this order: no such Digimon, none left, full, food gone bad on the floor.
    CommandResult feed_protein(uint32_t digimon);
    // Uses a bandage (injured) or a medicine (sick): it goes even when it fails, and cure_chance tells how often it
    // works. Refused, in this order: no such Digimon, an egg, not needed, none left.
    CommandResult cure(uint32_t digimon, Cure);
    Refusal can_cure(uint32_t digimon, Cure) const;
    // Pets it for an hour. Refused, in this order: no such Digimon, an egg, resting, eating or already being petted.
    CommandResult pet(uint32_t digimon);
    Refusal can_pet(uint32_t digimon) const;
    // Takes away every waste and the food gone bad of the cage it lives in, as the original's waste tool does one by one.
    CommandResult clean(uint32_t digimon);
    // The same for a cage by its ID, also one where nobody lives; its event tells of no Digimon (-1).
    CommandResult clean_cage(const std::string& cage);
    // One training session in a facility of the farm (docs/desenho-remake-ciclo-treino.md, "Treino"; training.cpp).
    // Refused, in this order: no such Digimon, no such facility on the farm, an egg, injured/sick/near death, resting,
    // HP not above max_hp / 10, a facility kind with no training (or not in `growth`).
    CommandResult train(uint32_t digimon, std::string_view facility, const GrowthData& growth);
    // Puts it in the farm's infirmary (infirmary_of) until it is full or woken (care.cpp). Refused, in this order: no
    // such Digimon, an egg, no infirmary on the farm, already resting, HP and TP full and no stress it would lower.
    CommandResult rest(uint32_t digimon, const GrowthData& growth);
    // rest's refusal (None when it would rest), without changing anything: the sheet's Rest button.
    Refusal can_rest(uint32_t digimon, const GrowthData& growth) const;
    // Takes it out of the infirmary. Refused: no such Digimon, not resting.
    CommandResult wake(uint32_t digimon);

    bool operator==(const Farm&) const = default;

    // Plays `minutes` minutes, one at a time; the events come in the order they happened. Care ticks on odd minutes
    // except 07:01; 22:00 is the night (pass_night) and 07:00 of the next day. With `growth`, each minute then runs
    // the growth rules (evolution.hpp: hatching and the early check at 07:00, the deadline check); without it, the
    // care alone. These are minutes at the base: a battle's minutes are come_home's (titles.hpp).
    std::vector<Event> step(uint32_t minutes, const GrowthData* growth = nullptr);
    // The early evolution check once a day (evolution.hpp), for the bridge to call after loading.
    std::vector<Event> enter(const GrowthData& growth);
};

// Whether the stage clock ticks in this minute: odd minutes, but not 07:01 (the original counts from when the base
// comes back, also after loading: 519 did not tick).
bool is_tick_minute(const Clock&);

// The care rules of one played minute and of the night (care.cpp). None of them acts on an egg. With `growth`, a
// Digimon resting, or living in a cage with timed effects, also gets them.
void tick_minute(Farm&, int32_t index, std::vector<Event>& events, const GrowthData* growth = nullptr);
void pass_night(Farm&, int32_t index, std::vector<Event>& events, const GrowthData* growth = nullptr);
// What the base does to a Digimon's counters when it opens again after a battle (arm9:0x02083064 runs
// arm9:0x020843CC with the units the battle kept, state + 0xC4, and no night): the stage clock and the waste counter
// take `units` at once, the hunger as the night's (without its floor of 3: fewer units than the hunger left to 240
// empty the satiety), a meal stops, and a Digimon resting in a cage of kind 15, 18 or 28 gets its timed effects
// (units / 2) / every times; contagion and company are cage_pass's. The food left on the floor, which the original's
// pass eats, is not, nor is its leaving out a Digimon whose stage clock is 0 (as the night's). None of it acts on an egg.
void pass_away(Farm&, int32_t index, uint32_t units, std::vector<Event>& events, const GrowthData* growth = nullptr);
// The farm's infirmary: of the cages on the plot, the one whose timed effect gives the most HP a tick (invented:
// docs/desenho-remake-fazenda.md; in the original the player drags the Digimon to one). nullptr when there is none.
const Facility* infirmary_of(const Farm&, const GrowthData&);
void eat_minute(Farm&, int32_t index, std::vector<Event>& events);
void start_meal(Digimon&);

}  // namespace remake::core
