// A team as text (docs/desenho-remake-codigos.md), with the battle fixture.
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <string>

#include "battle_fixture.hpp"
#include "team_code.hpp"

static int failures = 0;
#define CHECK(cond)                                                                    \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                                \
        }                                                                              \
    } while (0)

namespace {

using namespace remake::core;

BattleData data() {
    std::string error;
    auto t = SpeciesTable::load(growth_species_layer(1440, true), error);
    auto d = BattleData::load(battle_layer(), titles_layer(), *t, error);
    if (!d) std::fprintf(stderr, "battle data: %s\n", error.c_str());
    return *d;
}
Combatant koromon() {
    Combatant c;
    c.species = "koromon";
    c.digimon = 4;
    c.hp = 20;
    c.max_hp = 500;
    c.tp = 3;
    c.max_tp = 50;
    c.attack = 31, c.defense = 132, c.wisdom = 0, c.speed = 999;
    c.ap = {30, -7, 0, 200, 5};
    c.sp = {1, 29};
    c.strategy = Strategy::Support;
    c.nature = 7;
    c.boost = 3;
    return c;
}

void test_there_and_back() {
    const BattleData d = data();
    Combatant second = koromon();
    second.species = "numemon";
    second.strategy = Strategy::Normal;
    const std::string code = write_team_code({koromon(), second});
    CHECK(code.starts_with("DWC1-") && code.size() < 150);
    const ReadTeam r = read_team_code(code, d);
    CHECK(r.refusal == CodeRefusal::None && r.team.size() == 2);
    if (r.team.size() != 2) return;
    const Combatant& c = r.team[0];
    CHECK(c.species == "koromon" && c.digimon == -1 && c.hp == 500 && c.max_hp == 500 && c.tp == 50 && c.max_tp == 50);
    CHECK(c.attack == 31 && c.defense == 132 && c.wisdom == 0 && c.speed == 999);
    CHECK((c.ap == std::array<int32_t, 5>{30, -7, 0, 200, 5}) && (c.sp == std::array<uint32_t, 2>{1, 29}));
    CHECK(c.strategy == Strategy::Support && c.nature == 7 && c.boost == 0 && c.status == 0);
    CHECK(r.team[1].species == "numemon" && r.team[1].strategy == Strategy::Normal);
}

void test_as_people_paste_it() {
    const BattleData d = data();
    std::string code = write_team_code({koromon()});
    std::string low = " \n";
    for (const char c : code) {
        low += char(std::tolower(static_cast<unsigned char>(c)));
        if (c == '-') low += "\r\n ";
    }
    CHECK(read_team_code(low, d).refusal == CodeRefusal::None);
    std::string bare = code;
    std::erase(bare, '-');
    CHECK(read_team_code(bare, d).refusal == CodeRefusal::None);
    std::string misread = code;  // 0 and 1 as the letters they look like
    std::replace(misread.begin() + 5, misread.end(), '0', 'O');
    std::replace(misread.begin() + 5, misread.end(), '1', 'l');
    CHECK(read_team_code(misread, d).refusal == CodeRefusal::None);
}

void test_refusals() {
    const BattleData d = data();
    const std::string code = write_team_code({koromon()});
    CHECK(read_team_code("", d).refusal == CodeRefusal::Empty);
    CHECK(read_team_code(" \n-", d).refusal == CodeRefusal::Empty);
    CHECK(read_team_code("https://example.com", d).refusal == CodeRefusal::NotACode);
    CHECK(read_team_code("DWC", d).refusal == CodeRefusal::NotACode);
    CHECK(read_team_code("DWCX-00000", d).refusal == CodeRefusal::NotACode);
    CHECK(read_team_code("DWC2-00000", d).refusal == CodeRefusal::Newer);
    CHECK(read_team_code("DWC1-", d).refusal == CodeRefusal::Damaged);
    CHECK(read_team_code(code + "!", d).refusal == CodeRefusal::Damaged);
    CHECK(read_team_code(code + "00", d).refusal == CodeRefusal::Damaged);
    CHECK(read_team_code(std::string(kTeamCodeTop, '0'), d).refusal == CodeRefusal::NotACode);
    CHECK(read_team_code(code + std::string(kTeamCodeTop, '0'), d).refusal == CodeRefusal::Damaged);
    for (size_t k = 5; k < code.size(); k++) {  // cut anywhere, and any one character changed
        CHECK(read_team_code(code.substr(0, k), d).refusal == CodeRefusal::Damaged);
        if (code[k] == '-') continue;
        std::string bad = code;
        bad[k] = bad[k] == '7' ? '8' : '7';
        CHECK(read_team_code(bad, d).refusal == CodeRefusal::Damaged);
    }
    Combatant other = koromon();
    other.species = "nobodymon";
    const ReadTeam r = read_team_code(write_team_code({koromon(), other}), d);
    CHECK(r.refusal == CodeRefusal::UnknownSpecies && r.team.empty());
    other.species = "botamon";  // of a stage that does not fight
    CHECK(read_team_code(write_team_code({other}), d).refusal == CodeRefusal::UnknownSpecies);
}

void test_bounds() {
    const BattleData d = data();
    CHECK(write_team_code({}).empty());
    CHECK(write_team_code({koromon(), koromon(), koromon(), koromon()}).empty());
    Combatant c = koromon();
    c.max_hp = 4000000000u, c.max_tp = 4000000000u, c.attack = 4000000000u;
    c.ap = {INT32_MIN, INT32_MAX, 0, 0, 0};
    c.sp = {30, 4000000000u};
    c.nature = 99;
    const ReadTeam r = read_team_code(write_team_code({c}), d);
    CHECK(r.refusal == CodeRefusal::None && r.team.size() == 1);
    if (r.team.empty()) return;
    CHECK(r.team[0].max_hp == 9999 && r.team[0].max_tp == 9999 && r.team[0].attack == 9999);
    CHECK(r.team[0].ap[0] == -9999 && r.team[0].ap[1] == 9999);
    CHECK((r.team[0].sp == std::array<uint32_t, 2>{0, 0}) && r.team[0].nature < 8);
    Combatant named = koromon();
    named.species = std::string(65, 'a');  // longer than the format takes: no code, not one that cannot be read
    CHECK(write_team_code({koromon(), named}).empty());
    c.max_hp = 0;
    CHECK(read_team_code(write_team_code({c}), d).team.at(0).max_hp == 1);
}

}  // namespace

int main() {
    test_there_and_back();
    test_as_people_paste_it();
    test_refusals();
    test_bounds();
    if (failures) std::fprintf(stderr, "%d check(s) failed\n", failures);
    else std::puts("team code: all checks passed");
    return failures ? 1 : 0;
}
