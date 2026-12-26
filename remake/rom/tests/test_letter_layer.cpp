// The letters of the player's ROM (docs/rom-facts.md, "Cartas (`ov018`)"; docs/plano-remake-cartas.md, task 1): the
// records, the senders, the prices and the letters' battles, and the base-layer documents that carry them.
//   test_letter_layer <rom>
#include <algorithm>
#include <cstdio>
#include <set>
#include <string>
#include <vector>

#include "battle_tables.hpp"
#include "json.hpp"
#include "known_rom.hpp"
#include "letter_tables.hpp"
#include "ntr/rom.hpp"
#include "schema.hpp"
#include "species_table.hpp"

static int failures = 0;
#define CHECK(cond)                                                                    \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                                \
        }                                                                              \
    } while (0)

namespace {

using namespace remake::rom;
namespace core = remake::core;

bool valid(const std::string& schema, const std::string& text) {
    std::string error;
    const auto s = core::Schema::builtin(schema, error);
    const auto doc = core::json::parse(text);
    if (!s || !doc) {
        std::fprintf(stderr, "%s: %s\n", schema.c_str(), s ? "not JSON" : error.c_str());
        return false;
    }
    const auto errors = s->validate(*doc);
    if (!errors.empty()) std::fprintf(stderr, "%s: %s\n", schema.c_str(), core::describe(errors).c_str());
    return errors.empty();
}

}  // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::fprintf(stderr, "usage: test_letter_layer <rom>\n");
        return 2;
    }
    CHECK(one_line("a\\nb \\ c\n d\\n") == "a b c d");
    const ntr::Rom rom = ntr::Rom::open(argv[1]);
    CHECK(ydie::check_rom(rom).ok());
    const auto species = read_species(rom);
    const LetterTables t = read_letters(rom, species);
    CHECK(t.letters.size() == 200 && t.senders.size() == 12 && t.prices.size() == species.size());
    if (t.letters.size() != 200) return 1;
    CHECK(t.senders[0] == "President" && t.senders[4] == "David");
    for (const LetterRecord& r : t.letters) {
        CHECK(!r.text.empty() && r.text.find('\\') == std::string::npos);
        CHECK(r.forced ? r.minutes == 0 : (r.minutes == 360 || r.index < 2));
    }
    for (uint32_t n = 3; n <= 65; n++) CHECK(t.letters[n].sender == 3 && !t.letters[n].attachment);  // the tips
    for (uint32_t n = 94; n <= 105; n++) {  // the offers name the Digimon and carry a purchase
        CHECK(t.letters[n].attachment && t.letters[n].attachment->kind == Attachment::Buy);
        CHECK(t.letters[n].text.find("[5]") != std::string::npos);
    }
    CHECK(std::is_sorted(t.challenge_stages.begin(), t.challenge_stages.end()) && t.challenge_stages[0] == 3 &&
          t.challenge_stages[9] == 6);
    CHECK(std::all_of(t.prices.begin() + 8, t.prices.end(), [](uint32_t p) { return p < 10000000; }));

    const TitleTables titles = read_titles(rom, species);
    CHECK(titles.challenges.size() == 51);
    std::set<uint32_t> fights;
    for (const ChallengeEntry& c : titles.challenges) {
        CHECK(c.index >= 101 && c.index <= 151 && c.prize >= 3000 && !c.name.empty());
        CHECK(!c.team.empty() && c.team.size() <= 3);
        fights.insert(c.index);
    }
    CHECK(fights.size() == 51);
    for (uint32_t n = 123; n <= 174; n++) {  // the challengers' letters by rank, then the President's two
        const auto& a = t.letters[n].attachment;
        CHECK(a && a->kind == Attachment::Battle && a->value == int32_t(n < 173 ? 101 + (n - 123) : 151));
    }
    CHECK(t.letters[173].forced && t.letters[173].sender == 1 && !t.letters[174].forced);
    CHECK(valid("letters", letters_layer_json(t, species)));
    CHECK(valid("titles", titles_layer_json(titles, species)));

    if (failures) std::fprintf(stderr, "%d check(s) failed\n", failures);
    else std::printf("letter layer: all checks passed\n");
    return failures ? 1 : 0;
}
