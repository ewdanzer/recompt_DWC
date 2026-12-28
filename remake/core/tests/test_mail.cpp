// The letters (docs/plano-remake-cartas.md, task 2) with the fixtures' invented texts, prices and amounts: who writes
// and when, the box and its limit, the answers, the President, and the box in the save.
#include <algorithm>
#include <cstdio>
#include <set>
#include <string>

#include "battle_fixture.hpp"
#include "events.hpp"
#include "farm_json.hpp"
#include "mail.hpp"
#include "mail_fixture.hpp"
#include "save.hpp"
#include "titles.hpp"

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

SpeciesTable table() {
    std::string error;
    return *SpeciesTable::load(growth_species_layer(1440, true), error);
}
const BattleData& battle() {
    static const BattleData d = [] {
        std::string error;
        auto v = BattleData::load(battle_layer(), titles_layer(), table(), error);
        if (!v) std::fprintf(stderr, "battle data: %s\n", error.c_str());
        return *v;
    }();
    return d;
}
GrowthData growth(int capacity = 64) {
    std::string error;
    return GrowthData::load(kGrowthEvolutions, kGrowthFacilities, growth_rules(25, 7, capacity), table(), error).value();
}
const MailData& mail() {
    static const MailData d = [] {
        std::string error;
        auto v = MailData::load(letters_layer(), error);
        if (!v) std::fprintf(stderr, "letters: %s\n", error.c_str());
        return *v;
    }();
    return d;
}

// A Koromon (0) and a Numemon (1), well fed, on day `day` of the year at `minute`; the day's letter already came and
// the box is empty.
Farm farm(uint32_t day, uint32_t minute, uint64_t seed = 1) {
    std::string error;
    const SpeciesTable t = table();
    Farm f = *new_game(t, error);
    Digimon& d = f.digimon[0];
    d.species = "koromon";
    d.stage = 2;
    d.stage_clock = 0;
    d.next_hunger = 100000;
    apply_species(d, t);
    Digimon n = d;
    n.species = "numemon";
    n.stage = 3;
    apply_species(n, t);
    f.digimon.push_back(n);
    f.clock.minutes = day * kMinutesPerDay + minute;
    f.rng = seed;
    f.mail.day = f.mail.title_day = day;
    return f;
}
std::vector<uint32_t> records(const Farm& f) {
    std::vector<uint32_t> out;
    for (const Letter& l : f.mail.letters) out.push_back(l.record);
    return out;
}
std::vector<Event> run(Farm& f, uint32_t minutes) { return play(f, minutes, nullptr, mail(), battle()); }

void test_data() {
    std::string error;
    CHECK(mail().letter(3) && mail().letter(3)->sender == 3 && mail().sender(3) == "Elder" && mail().sender(0).empty());
    CHECK(mail().sender(99).empty() && !mail().letter(500) && mail().left_out(500) && mail().left_out(7) && !mail().left_out(4));
    CHECK(!mail().left_out(3) && mail().price("numemon") == 2000 && mail().price("nobody") == 0);
    CHECK(mail().letter(123)->challenge == "challenge_101" && mail().letter(190)->attached == Attached::Other);
    CHECK(mail().challenge_stage(4) == 3 && mail().challenge_stage(5) == 4 && mail().challenge_stage(50) == 4);
    CHECK(!MailData::load("", error) && error == "base letters: empty");
    CHECK(!MailData::load("{}", error));
    CHECK(!MailData::load(replace_once(letters_layer(), "\"record\": 4,", "\"record\": 3,"), error) &&
          error == "base letters: letters[4].record: 3 repeats");
}

void test_the_farm_plays_as_before() {
    // with nothing due, the farm after play is the farm after step
    Farm a = farm(1, 480), b = a;
    const auto ea = run(a, 100);
    const auto eb = b.step(100);
    CHECK(a == b && ea == eb);
}

void test_daily() {
    // the new game's first minute brings the season's letter, once
    std::string error;
    Farm f = *new_game(table(), error);
    const auto events = run(f, 1);
    CHECK(records(f) == std::vector<uint32_t>{66});
    CHECK(events.size() == 1 && events[0].kind == EventKind::Letter && events[0].outcome == 66);
    CHECK(f.mail.letters[0].minutes == 360 && !f.mail.letters[0].read);
    run(f, 1);
    CHECK(f.mail.letters.size() == 1);
    // the season and the year choose it
    Farm winter = farm(24, 480);
    winter.clock.year = 2;
    winter.mail.day.reset();
    run(winter, 1);
    CHECK(records(winter) == std::vector<uint32_t>{66 + 3 + 8});
    // the other days: tips in order past the ones left out, and one day in 25 a chat, never a left out one
    std::set<uint32_t> chats;
    std::vector<uint32_t> tips;
    Farm d = farm(1, 480, 7);
    const std::vector<Digimon> well = d.digimon;
    for (int day = 0; day < 4000; day++) {
        d.digimon = well;  // nobody cares for them here
        d.waste.clear();
        d.mail.day.reset();
        d.mail.letters.clear();
        run(d, 1);
        d.clock.minutes = 1440 + 480;
        if (d.mail.letters.empty()) continue;
        const uint32_t r = d.mail.letters[0].record;
        CHECK(d.mail.letters.size() == 1 && !mail().left_out(r));
        if (r >= 175) {
            chats.insert(r);
            if (r >= 185) CHECK(d.mail.letters[0].species == "koromon" || d.mail.letters[0].species == "numemon");
        } else {
            tips.push_back(r);
        }
    }
    CHECK(chats.size() == 15 && *chats.begin() == 175 && *chats.rbegin() == 189);
    CHECK(tips.size() == 46 && tips[0] == 3 && tips[1] == 4 && std::is_sorted(tips.begin(), tips.end()) &&
          tips.back() == 63);
    // a day that starts while the farm plays brings one
    Farm night = farm(4, 1319);
    run(night, 2);
    CHECK(night.mail.letters.size() == 1 && night.mail.day == 5u);
}

void test_box_and_time() {
    Farm f = farm(1, 480);
    f.mail.letters = {Letter{3, 2}, Letter{6, 1}, Letter{kPresidentLetter, 0}};
    run(f, 1);
    CHECK(records(f) == (std::vector<uint32_t>{3, kPresidentLetter}));  // its time is over; the forced one waits
    run(f, 1);
    CHECK(records(f) == std::vector<uint32_t>{kPresidentLetter});
    // a fifth letter is lost
    Farm full = farm(1, 480);
    full.mail.letters.assign(4, Letter{3, 300});
    full.mail.day.reset();
    CHECK(run(full, 1).empty() && full.mail.letters.size() == 4 && full.mail.day == 1u);
    CHECK(!drop_letter(full, 4) && drop_letter(full, 3) && full.mail.letters.size() == 3);
}

void test_title_notice() {
    // spring day 3: the fixture's Spring Cup; from 7:00 to before 15:00, once, until 15:00
    Farm f = farm(2, 600);
    f.mail.title_day.reset();
    run(f, 1);
    CHECK(records(f) == std::vector<uint32_t>{2} && f.mail.letters[0].minutes == 900 - 601);
    drop_letter(f, 0);
    run(f, 5);
    CHECK(f.mail.letters.empty());
    // time away (a battle, a hunt) does not count it down: it is gone all the same from 15:00, and on another day
    for (const uint32_t minutes : {2u * 1440 + 900, 3u * 1440 + 480}) {
        Farm away = farm(2, 600);
        away.mail.title_day.reset();
        run(away, 1);
        away.clock.minutes = minutes;
        std::vector<Event> events;
        back_home(away, mail(), battle(), events);
        CHECK(std::ranges::count(records(away), 2u) == 0);
    }
    const auto none = [](Farm g) {
        g.mail.title_day.reset();
        run(g, 1);
        return g.mail.letters.empty();
    };
    CHECK(none(farm(2, 899)) && none(farm(1, 600)));  // 15:00; a day without a title
    Farm won = farm(2, 600);
    won.titles_won = {{"title_0", 0}};
    CHECK(none(won));
    // autumn day 5: the event, only for who may enter it
    Farm event = farm(20, 600);
    CHECK(none(event));
    event.classification = 1;
    CHECK(!none(event));
}

void test_first_times() {
    Farm f = farm(1, 485);
    f.digimon[0].satiety = 2;  // hungry below 3 (ov018:0x0212DB38)
    f.digimon[0].stress = 90;
    f.digimon[1].injured = true;
    run(f, 1);
    CHECK(records(f) == (std::vector<uint32_t>{82, 83, 85}));
    run(f, 1);
    CHECK(f.mail.letters.size() == 3);  // each once in the box
    read_letter(f, mail(), 0);
    CHECK(f.mail.letters[0].read && f.mail.told == std::vector<uint32_t>{82});
    f.mail.letters.clear();
    run(f, 1);
    CHECK(records(f) == (std::vector<uint32_t>{83, 85}));  // the one read does not come again
    // sick, and near death
    Farm s = farm(1, 485);
    s.digimon[0].stress = 89;
    s.digimon[1].sick = s.digimon[1].near_death = true;
    s.digimon[1].untreated = 1200;
    run(s, 1);
    CHECK(records(s) == (std::vector<uint32_t>{84, 86}));
    // from what happened: an evolution, a full farm, an egg
    Farm e = farm(1, 485);
    std::vector<Event> events = {{EventKind::Evolved, 0, 0}, {EventKind::Blocked, 1, 0}, {EventKind::Lost, 1, 0}};
    back_home(e, mail(), battle(), events);
    CHECK(records(e) == (std::vector<uint32_t>{87, 92, 89}) && events.size() == 6);
    // an egg is neither hungry nor stressed
    Farm egg = farm(1, 485);
    egg.digimon[0].stage = 0;
    egg.digimon[0].satiety = 0;
    egg.digimon[0].hatch_at = 100000;
    run(egg, 1);
    CHECK(egg.mail.letters.empty());
}

void test_offers() {
    std::set<uint32_t> prices, writers;
    int neglected = 0, sent = 0;
    for (uint64_t seed = 1; seed <= 3000; seed++) {
        Farm f = farm(1, 599, seed);
        f.digimon[1].care_mistakes = 3;
        f.digimon[1].battles = 0;
        f.digimon[1].satiety = 0;
        f.mail.told = {82};
        run(f, 1);
        if (f.mail.letters.empty()) continue;
        const Letter& l = f.mail.letters[0];
        sent++;
        if (l.record == 100) {
            neglected++;
            CHECK(l.digimon == 1 && l.price == 2000);
        } else {
            CHECK(l.record >= 94 && l.record <= 98);
            writers.insert(l.record);
            const uint32_t base = l.digimon == 0 ? 1000 : 2000;
            CHECK(l.price % (base / 10) == 0);
            prices.insert(l.price * 10 / base);
        }
    }
    CHECK(prices == (std::set<uint32_t>{8, 9, 10, 11}) && writers.size() == 5);
    CHECK(neglected > 90 && neglected < 220 && sent - neglected > 15 && sent - neglected < 80);
    // not at another hour, not with a letter waiting, not for the only Digimon
    for (uint64_t seed = 1; seed <= 400; seed++) {
        Farm other = farm(1, 659, seed);
        run(other, 1);
        Farm waiting = farm(1, 599, seed);
        waiting.mail.letters = {Letter{3, 300}};
        run(waiting, 1);
        Farm alone = farm(1, 599, seed);
        alone.digimon.pop_back();
        run(alone, 1);
        CHECK(other.mail.letters.empty() && waiting.mail.letters.size() == 1 && alone.mail.letters.empty());
    }
}

void test_offer_after_a_title() {
    int came = 0;
    for (uint64_t seed = 1; seed <= 200; seed++) {
        Farm f = farm(1, 700, seed);
        while (f.digimon.size() < 5) f.digimon.push_back(f.digimon[1]);
        std::vector<Event> events = {{EventKind::Fought, 1, 0, 1}, {EventKind::TitleWon, -1, 0}};
        back_home(f, mail(), battle(), events);
        if (f.mail.letters.empty()) continue;
        came++;
        const Letter& l = f.mail.letters[0];
        CHECK(l.record >= 101 && l.record <= 105 && l.digimon == 1 && l.price >= 4800 && l.price <= 7200);
        // four Digimon: nobody asks; a free battle won neither
        Farm four = farm(1, 700, seed);
        std::vector<Event> same = {{EventKind::Fought, 1, 0, 1}, {EventKind::TitleWon, -1, 0}};
        back_home(four, mail(), battle(), same);
        Farm free = farm(1, 700, seed);
        while (free.digimon.size() < 5) free.digimon.push_back(free.digimon[1]);
        std::vector<Event> no_title = {{EventKind::Fought, 1, 0, 1}};
        back_home(free, mail(), battle(), no_title);
        CHECK(four.mail.letters.empty() && free.mail.letters.empty());
    }
    CHECK(came > 60 && came < 140);
}

void test_challenges() {
    std::set<uint32_t> who;
    int came = 0;
    for (uint64_t seed = 1; seed <= 4000; seed++) {
        Farm f = farm(1, 16 * 60 - 1, seed);
        f.rank = 2;
        run(f, 1);
        if (f.mail.letters.empty()) continue;
        came++;
        const Letter& l = f.mail.letters[0];
        CHECK(l.record >= 123 && (l.record - 123) % 10 == 2 && l.challenge == mail().letter(l.record)->challenge);
        CHECK(l.field < battle().tables().fields);
        who.insert((l.record - 123) / 10);
    }
    CHECK(who.size() == 5 && came > 130 && came < 280);
    for (uint64_t seed = 1; seed <= 400; seed++) {
        Farm noon = farm(1, 11 * 60 - 1, seed), weak = farm(1, 16 * 60 - 1, seed);
        weak.rank = 5;  // it asks for stage 4
        run(noon, 1);
        run(weak, 1);
        CHECK(noon.mail.letters.empty() && weak.mail.letters.empty());
    }
}

void test_president() {
    Farm f = farm(1, 485);
    f.classification = 3;
    f.mail.letters.assign(4, Letter{3, 300});
    run(f, 1);
    CHECK(f.mail.letters.size() == 4 && due(f, mail()) == -1);  // no room yet: it is not lost
    drop_letter(f, 0);
    run(f, 1);
    CHECK(f.mail.letters.back().record == kPresidentLetter && due(f, mail()) == 3);
    CHECK(f.mail.letters.back().challenge == "challenge_151");
    read_letter(f, mail(), 3);
    CHECK(due(f, mail()) == -1);
    f.mail.letters.erase(f.mail.letters.begin(), f.mail.letters.begin() + 3);
    run(f, 400);
    CHECK(records(f) == std::vector<uint32_t>{kPresidentLetter});  // it waits for the answer
    // the rematch: 12:00 of a season's first day, not while the first letter waits, not without having read it
    Farm r = farm(8, 719);
    r.classification = 3;
    r.mail.told = {kPresidentLetter};
    Farm waits = r, other_day = farm(9, 719), before = farm(8, 719);
    run(r, 1);
    CHECK(records(r) == std::vector<uint32_t>{kRematchLetter} && r.mail.letters[0].challenge == "challenge_151");
    waits.mail.letters = {Letter{kPresidentLetter, 0, true}};
    run(waits, 1);
    CHECK(waits.mail.letters.size() == 1);
    other_day.classification = 3;
    other_day.mail.told = {kPresidentLetter};
    run(other_day, 1);
    run(before, 1);
    CHECK(other_day.mail.letters.empty() && before.mail.letters.empty());
    // the first letter, read and waiting, does not stop the challenges
    int came = 0;
    for (uint64_t seed = 1; seed <= 400; seed++) {
        Farm c = farm(1, 16 * 60 - 1, seed);
        c.classification = 3;
        c.mail.told = {kPresidentLetter};
        c.mail.letters = {Letter{kPresidentLetter, 0, true}};
        run(c, 1);
        came += int(c.mail.letters.size()) - 1;
    }
    CHECK(came > 0);
}

// The famous teams (docs/desenho-remake-cartas.md, "Presente por vencer um time famoso"), over invented ones.
void test_gifts() {
    std::string error;
    const std::string rules = R"({"format": 1, "left_out": [], "gifts": [
        {"record": 109, "team": ["koromon", "numemon", "monzaemon"], "digimon": "tokomon"},
        {"record": 110, "team": ["numemon", "numemon", "koromon"], "digimon": "andromon"}]})";
    const auto data = MailData::load(letters_layer(), rules, error);
    CHECK(data);
    if (!data) return;
    const GrowthData g = growth();
    CHECK(data->gift_for({"monzaemon", "koromon", "numemon"})->record == 109);  // whatever the order
    CHECK(data->gift_for({"numemon", "koromon", "numemon"})->digimon == "andromon");
    CHECK(!data->gift_for({"koromon", "koromon", "numemon"}) && !data->gift_for({"koromon", "numemon"}));
    Farm f = farm(1, 485);
    std::vector<Event> events;
    CHECK(!send_gift(f, *data, {"numemon", "numemon", "numemon"}, events) && events.empty());
    CHECK(send_gift(f, *data, {"monzaemon", "koromon", "numemon"}, events));
    CHECK(records(f) == std::vector<uint32_t>{109} && f.mail.letters[0].species == "tokomon");
    CHECK(events.size() == 1 && events[0].kind == EventKind::Letter && due(f, *data) == 0);
    CHECK(!send_gift(f, *data, {"monzaemon", "koromon", "numemon"}, events));  // one at a time
    // it stays in the box until it is answered, and across the save
    read_letter(f, *data, 0);
    Farm later = f;
    play(later, 600, nullptr, *data, battle());
    CHECK(std::count_if(later.mail.letters.begin(), later.mail.letters.end(),
                        [](const Letter& l) { return l.record == 109; }) == 1);
    // no room: refused, and the letter waits
    CHECK(accept_letter(f, *data, 0) == LetterRefusal::NoData);  // without the growth data nothing can be made
    const Farm full = f;
    const GrowthData small = growth(1);
    CHECK(accept_letter(f, *data, 0, &small) == LetterRefusal::NoRoom && f == full);
    CHECK(accept_letter(f, *data, 0, &g) == LetterRefusal::None && f.digimon.size() == 3 && f.mail.letters.empty());
    const Digimon& d = f.digimon[2];
    CHECK(d.species == "tokomon" && d.hp == d.max_hp && d.max_hp > 0 && d.satiety == d.care.max_satiety && f.money == full.money);
    CHECK(std::find(f.guide.seen.begin(), f.guide.seen.end(), "tokomon") != f.guide.seen.end());
    // it lives on the farm: no other comes (ov019:0x02115B38)
    CHECK(!send_gift(f, *data, {"monzaemon", "koromon", "numemon"}, events) && f.mail.letters.empty());
    // the box is full: lost, as any fifth letter; the team can be beaten again
    f.mail.letters = {Letter{3, 300}, Letter{4, 300}, Letter{5, 300}, Letter{6, 300}};
    CHECK(!send_gift(f, *data, {"numemon", "numemon", "koromon"}, events) && f.mail.letters.size() == 4);
    // the game's own list: the eight of the original, each with its letter
    CHECK(mail().gifts().size() == 8 && mail().gift_for({"warumonzaemon", "monzaemon", "pandamon"})->digimon == "yukiagumon");
    std::set<uint32_t> kept;
    for (const Gift& one : mail().gifts()) kept.insert(one.record);
    CHECK(*kept.begin() == 109 && *kept.rbegin() == 116 && kept.size() == 8);
    // a rule for a letter that is no gift
    CHECK(!MailData::load(letters_layer(), R"({"format": 1, "left_out": [], "gifts": [
        {"record": 3, "team": ["koromon", "numemon", "monzaemon"], "digimon": "tokomon"}]})", error));
    CHECK(error.find("gifts[0].record") != std::string::npos);
}

// Let go (docs/desenho-remake-fazenda.md, "Despedir-se"): whoever it is, but never the last one.
void test_let_go() {
    Farm f = farm(1, 485);
    f.waste = {{0, "koromon", 1}, {1, "numemon", 2}};
    f.mail.letters = {Letter{94, 300}, Letter{95, 300}};
    f.mail.letters[0].digimon = 0;
    f.mail.letters[1].digimon = 1;
    const Farm before = f;
    const std::string second = f.digimon[1].species;
    CHECK(let_go(f, 2) == Refusal::NoSuchDigimon && f == before);
    CHECK(let_go(f, 0) == Refusal::None && f.digimon.size() == 1 && f.digimon[0].species == second);
    CHECK(f.money == before.money && f.waste.size() == 1 && f.waste[0].digimon == 0);
    CHECK(records(f) == std::vector<uint32_t>{95} && f.mail.letters[0].digimon == 0);
    const Farm one = f;
    CHECK(let_go(f, 0) == Refusal::LastDigimon && f == one);
}

void test_answers() {
    Farm f = farm(1, 485);
    f.digimon.push_back(f.digimon[1]);
    f.digimon[2].hp = 7;
    f.waste = {{0, "koromon", 1}, {1, "numemon", 2}, {2, "numemon", 3}};
    f.mail.letters = {Letter{94, 300}, Letter{95, 300}, Letter{185, 300}, Letter{3, 300}};
    f.mail.letters[0].digimon = 1;
    f.mail.letters[0].price = 900;
    f.mail.letters[1].digimon = 2;
    f.mail.letters[1].price = 800;
    const uint32_t money = f.money;
    CHECK(accept_letter(f, mail(), 9) == LetterRefusal::NoSuchLetter);
    CHECK(accept_letter(f, mail(), 3) == LetterRefusal::Nothing && f.mail.letters.size() == 4);
    CHECK(accept_letter(f, mail(), 2) == LetterRefusal::None && f.money == money + 10);
    // the one in the middle is sold: the waste and the other offer still point at the right ones
    CHECK(accept_letter(f, mail(), 0) == LetterRefusal::None && f.money == money + 910);
    CHECK(f.digimon.size() == 2 && f.digimon[1].hp == 7);
    CHECK(f.waste.size() == 2 && f.waste[0].digimon == 0 && f.waste[1].digimon == 1 && f.waste[1].minutes == 3);
    CHECK(records(f) == (std::vector<uint32_t>{95, 3}) && f.mail.letters[0].digimon == 1);
    remove_digimon(f, 0);
    CHECK(f.mail.letters[0].digimon == 0);
    CHECK(accept_letter(f, mail(), 0) == LetterRefusal::LastDigimon && f.digimon.size() == 1);
    // the asked one becomes an egg, or goes: the offer goes
    f.digimon[0].stage = 0;
    run(f, 1);
    CHECK(records(f) == std::vector<uint32_t>{3});
    // a challenge is answered by fighting it
    f.mail.letters = {Letter{123, 300}};
    f.mail.letters[0].challenge = "challenge_101";
    CHECK(accept_letter(f, mail(), 0) == LetterRefusal::Battle && f.mail.letters.size() == 1);
    // money stops at what the save holds
    f.money = 2147483640;
    f.mail.letters = {Letter{189, 300}};
    CHECK(accept_letter(f, mail(), 0) == LetterRefusal::None && f.money == 2147483647);
}

void test_save() {
    std::string error;
    Farm f = farm(1, 485);
    f.mail.letters = {Letter{94, 300, true, 1, 900}, Letter{123, 20}, Letter{185, 10}};
    f.mail.letters[1].challenge = "challenge_101";
    f.mail.letters[1].field = 2;
    f.mail.letters[2].species = "koromon";
    f.mail.told = {82, 173};
    f.mail.tip = 12;
    const auto back = farm_from_json(farm_to_json(f), table(), error);
    CHECK(back && back->mail == f.mail);
    // an offer for a Digimon that is not there: the letter goes, the farm loads
    f.mail.letters[0].digimon = 9;
    const auto odd = farm_from_json(farm_to_json(f), table(), error);
    CHECK(odd && records(*odd) == (std::vector<uint32_t>{123, 185}));
    // a v5 save gets the new game's box
    json::Value v5 = *json::parse(write_save(f, 1, "x"));
    json::Value old_farm = *v5.find("farm");
    old_farm.erase("mail");
    v5.set("farm", old_farm);
    v5.set("version", int64_t(5));
    const SaveRead r = read_save(json::write(v5), table());
    CHECK(r.status == SaveStatus::Migrated && r.farm && r.farm->mail == Mail{});
}

}  // namespace

int main() {
    test_data();
    test_the_farm_plays_as_before();
    test_daily();
    test_box_and_time();
    test_title_notice();
    test_first_times();
    test_offers();
    test_offer_after_a_title();
    test_challenges();
    test_president();
    test_gifts();
    test_let_go();
    test_answers();
    test_save();
    if (failures) std::fprintf(stderr, "%d check(s) failed\n", failures);
    else std::printf("mail: all checks passed\n");
    return failures ? 1 : 0;
}
