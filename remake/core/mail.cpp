#include "mail.hpp"

#include <algorithm>
#include <limits>

#include "calendar.hpp"
#include "data_files.hpp"
#include "events.hpp"
#include "evolution.hpp"
#include "health.hpp"
#include "hunt.hpp"
#include "json.hpp"
#include "rng.hpp"
#include "schema.hpp"
#include "titles.hpp"

namespace remake::core {

namespace {

// The records by what sends them (docs/rom-facts.md, "Cartas (`ov018`)").
constexpr uint32_t kTitleNotice = 2;                  // ov018:0x02125450
constexpr uint32_t kFirstTip = 3, kLastTip = 65;      // ov018:0x0212DDA8
constexpr uint32_t kFirstSeason = 66, kLastSeason = 81;  // ov018:0x0212DDE8
constexpr uint32_t kFirstTold = 82, kLastTold = 93;   // arm9:0x0208CAA4
constexpr uint32_t kHungry = 82, kStressed = 83, kSick = 84, kInjured = 85, kNearDeath = 86, kEvolved = 87, kEgg = 89,
                   kNoRoom = 92;                      // ov018:0x0212DB38
constexpr uint32_t kFirstOffer = 94, kNeglectedOffer = 100, kFirstTitleOffer = 101;  // ov018:0x0212D580
constexpr uint32_t kFirstChallenge = 123;             // ov018:0x0212D96C
constexpr uint32_t kFirstChat = 175, kFirstFound = 185, kLastChat = 195;  // ov018:0x0212DE60
constexpr uint32_t kWriters = 5, kChallengers = 5;
constexpr uint32_t kChatOneIn = 25;                   // ov018:0x021165B0
constexpr uint32_t kNoticeFrom = 420, kNoticeUntil = 900;  // ov018:0x02125450: 07:00 to before 15:00
constexpr uint32_t kFarmForTitleOffer = 5;            // ov019:0x02115C90
constexpr uint32_t kLastField = 6;                    // ov010:0x0211A94C: the President's
constexpr uint32_t kDrawnFields[] = {0, 1, 2, 3, 4, 5, 7};
constexpr uint32_t kMoneyTop = uint32_t(std::numeric_limits<int32_t>::max());  // farm.schema.json

uint32_t today(const Farm& f) { return day_of_year(f.clock) + 32 * f.clock.year; }

bool in_box(const Farm& f, uint32_t record) {
    return std::any_of(f.mail.letters.begin(), f.mail.letters.end(),
                       [&](const Letter& l) { return l.record == record; });
}
bool was_told(const Farm& f, uint32_t record) {
    return std::find(f.mail.told.begin(), f.mail.told.end(), record) != f.mail.told.end();
}

struct Post {  // the farm's mail in one minute, or on coming back
    Farm& f;
    const MailData& data;
    const BattleData& battle;
    std::vector<Event>& events;

    // arm9:0x0208B73C: at the box's end; lost when there are four
    bool send(Letter l) {
        const LetterDef* def = data.letter(l.record);
        if (!def || f.mail.letters.size() >= kMailBox) return false;
        if (!l.minutes) l.minutes = def->minutes;
        f.mail.letters.push_back(std::move(l));
        events.push_back({EventKind::Letter, -1, f.clock.minutes, int32_t(def->record)});
        return true;
    }
    // ov018:0x0212DE18, and the mark arm9:0x0208CAA4 leaves on reading
    void send_first_time(uint32_t record) {
        if (!was_told(f, record) && !in_box(f, record)) send(Letter{record});
    }

    // A forced letter already read waits without stopping the others (invented: docs/desenho-remake-cartas.md, "Regras
    // do remake", "Fila vazia").
    bool box_is_empty() const {
        return std::all_of(f.mail.letters.begin(), f.mail.letters.end(), [&](const Letter& l) {
            const LetterDef* def = data.letter(l.record);
            return def && def->forced && l.read;
        });
    }

    // arm9:0x0208B964: a letter whose time ends goes; a forced one waits
    void count_down() {
        std::erase_if(f.mail.letters, [&](Letter& l) {
            const LetterDef* def = data.letter(l.record);
            if (def && def->forced) return false;
            if (l.minutes) l.minutes--;
            return l.minutes == 0;
        });
    }

    // Invented (docs/desenho-remake-cartas.md, "Oferta"): an offer for one that became an egg goes. So does what the
    // layers no longer have.
    void withdraw() {
        std::erase_if(f.mail.letters, [&](const Letter& l) {
            if (!data.letter(l.record)) return true;
            // until 15:00 of its day (ov018:0x02125450), the time away included
            if (l.record == kTitleNotice && (f.mail.title_day != today(f) || minute_of_day(f.clock) >= kNoticeUntil))
                return true;
            if (!l.challenge.empty() && battle.loaded() && !battle.challenge(l.challenge)) return true;
            return l.digimon >= 0 && (size_t(l.digimon) >= f.digimon.size() || f.digimon[size_t(l.digimon)].stage == 0);
        });
    }

    // ov018:0x021165B0
    void daily() {
        if (f.mail.day == today(f)) return;
        f.mail.day = today(f);
        if (day_of_season(f.clock) == 0) {
            send(Letter{std::min(kFirstSeason + season(f.clock) + 4 * f.clock.year, kLastSeason)});
            return;
        }
        Rng rng{f.rng};
        if (rng.below(kChatOneIn) == 0) {
            std::vector<uint32_t> grown;
            for (uint32_t i = 0; i < f.digimon.size(); i++)
                if (f.digimon[i].stage > 0) grown.push_back(i);
            std::vector<uint32_t> chats;
            for (uint32_t r = kFirstChat; r <= kLastChat; r++)
                if (!data.left_out(r) && (r < kFirstFound || !grown.empty())) chats.push_back(r);
            if (chats.empty()) return;
            Letter l{chats[rng.below(uint32_t(chats.size()))]};
            if (l.record >= kFirstFound) l.species = f.digimon[grown[rng.below(uint32_t(grown.size()))]].species;
            send(std::move(l));
            return;
        }
        while (kFirstTip + f.mail.tip <= kLastTip && data.left_out(kFirstTip + f.mail.tip)) f.mail.tip++;
        if (kFirstTip + f.mail.tip <= kLastTip) send(Letter{kFirstTip + f.mail.tip++});
    }

    // ov018:0x02125450
    void title_notice() {
        const uint32_t minute = minute_of_day(f.clock);
        if (f.mail.title_day == today(f) || minute < kNoticeFrom || minute >= kNoticeUntil) return;
        const EventData* e = todays_event(f, battle);
        bool open = e && f.classification >= event_class(*e);
        for (const Title& t : battle.titles())
            open = open || (t.index < kYearTitles && title_today(f, t) && minute < t.end_minute && !won_this_year(f, t));
        if (!open) return;
        Letter l{kTitleNotice};
        l.minutes = kNoticeUntil - minute;
        if (send(std::move(l))) f.mail.title_day = today(f);
    }

    // ov018:0x0212DB38 and the others of the first time
    void first_times(const std::vector<Event>& happened) {
        for (const Event& e : happened) {
            if (e.kind == EventKind::Evolved) send_first_time(kEvolved);
            if (e.kind == EventKind::Blocked) send_first_time(kNoRoom);
            if (e.kind == EventKind::Lost) send_first_time(kEgg);
        }
        const auto any = [&](auto&& is) {
            return std::any_of(f.digimon.begin(), f.digimon.end(), [&](const Digimon& d) { return d.stage && is(d); });
        };
        if (any([](const Digimon& d) { return d.satiety < kHungryBelow; })) send_first_time(kHungry);
        if (any([](const Digimon& d) { return d.stress >= kStressedAt; })) send_first_time(kStressed);
        if (any([](const Digimon& d) { return d.sick; })) send_first_time(kSick);
        if (any([](const Digimon& d) { return d.injured; })) send_first_time(kInjured);
        if (any([](const Digimon& d) { return d.near_death; })) send_first_time(kNearDeath);
    }

    // `tenths` of the base price around it: base / 10 * (tenths - 2)
    void send_offer(uint32_t record, uint32_t digimon, uint32_t base, uint32_t tenths) {
        Letter l{record};
        l.digimon = int32_t(digimon);
        l.price = base + base / 10 * tenths - 2 * (base / 10);
        if (base) send(std::move(l));
    }

    // ov018:0x0212D580
    void offers() {
        const uint32_t minute = minute_of_day(f.clock);
        if ((minute != 600 && minute != 900 && minute != 1200) || f.digimon.size() < 2 || !box_is_empty()) return;
        Rng rng{f.rng};
        const uint32_t r = rng.below(100);
        if (r >= 10) return;
        const uint32_t stage = r < 5 ? rng.below(7) : 0;
        for (uint32_t i = 0; i < f.digimon.size(); i++) {
            const Digimon& d = f.digimon[i];
            const uint32_t base = data.price(d.species);
            if (d.stage == 0) continue;
            if (r < 5 && d.stage == stage) {
                const uint32_t writer = rng.below(kWriters);
                send_offer(kFirstOffer + writer, i, base, rng.below(4));
                return;
            }
            if (r >= 5 && d.battles == 0 && d.care_mistakes > 2 && d.satiety == 0) {
                send_offer(kNeglectedOffer, i, base, 2);
                return;
            }
        }
    }

    // ov019:0x02115C90 marks a fighter and the base sends the letter; which one is drawn among those who fought
    // (invented: docs/desenho-remake-cartas.md, "Oferta")
    void title_offer(const std::vector<Event>& happened) {
        bool won = false;
        std::vector<uint32_t> fought;
        for (const Event& e : happened) {
            won = won || e.kind == EventKind::TitleWon || e.kind == EventKind::Qualified;
            if (e.kind != EventKind::Fought || e.digimon < 0 || size_t(e.digimon) >= f.digimon.size()) continue;
            const uint32_t i = uint32_t(e.digimon);
            if (f.digimon[i].stage && std::find(fought.begin(), fought.end(), i) == fought.end()) fought.push_back(i);
        }
        if (!won || fought.empty() || f.digimon.size() < kFarmForTitleOffer || !box_is_empty()) return;
        Rng rng{f.rng};
        if (rng.below(2)) return;
        const uint32_t i = fought[rng.below(uint32_t(fought.size()))];
        const uint32_t writer = rng.below(kWriters);
        send_offer(kFirstTitleOffer + writer, i, 3 * data.price(f.digimon[i].species), rng.below(5));
    }

    bool send_battle(uint32_t record, bool last) {
        const LetterDef* def = data.letter(record);
        const uint32_t fields = battle.tables().fields;
        if (!def || def->challenge.empty() || !battle.challenge(def->challenge) || !fields) return false;
        if (f.mail.letters.size() >= kMailBox) return false;
        Letter l{record};
        l.challenge = def->challenge;
        if (last) {
            l.field = kLastField < fields ? kLastField : 0;
        } else {
            const auto end = std::partition_point(std::begin(kDrawnFields), std::end(kDrawnFields),
                                                  [&](uint32_t k) { return k < fields; });
            l.field = kDrawnFields[Rng{f.rng}.below(uint32_t(end - std::begin(kDrawnFields)))];
        }
        return send(std::move(l));
    }

    // ov018:0x0212D96C
    void challenges() {
        const uint32_t minute = minute_of_day(f.clock);
        if (minute % 60 || minute < 13 * 60 || minute > 18 * 60 || !battle.loaded() || !box_is_empty()) return;
        const uint32_t stage = data.challenge_stage(f.rank);
        if (std::none_of(f.digimon.begin(), f.digimon.end(), [&](const Digimon& d) { return d.stage >= stage; })) return;
        Rng rng{f.rng};
        const uint32_t who = rng.below(kChallengers);
        if (rng.below(100) % 20) return;
        send_battle(kFirstChallenge + 10 * who + std::min(f.rank, 9u), false);
    }

    // The first letter after the championship, as soon as there is room; then one at noon of each season's first day
    void president() {
        if (f.classification < kChampionClass || in_box(f, kPresidentLetter)) return;
        if (!was_told(f, kPresidentLetter)) {
            send_battle(kPresidentLetter, true);
        } else if (day_of_season(f.clock) == 0 && minute_of_day(f.clock) == 720 && !in_box(f, kRematchLetter)) {
            send_battle(kRematchLetter, true);
        }
    }
};

}  // namespace

std::optional<MailData> MailData::load(std::string_view base, std::string_view rules, std::string& error) {
    if (base.empty()) {
        error = "base letters: empty";
        return std::nullopt;
    }
    const auto layer = read_layer(base, "letters", "base letters", error);
    if (!layer) return std::nullopt;
    const auto remake = read_layer(rules, "letter_rules", "remake letters", error);
    if (!remake) return std::nullopt;
    MailData out;
    for (const json::Value& s : layer->find("senders")->items()) out.senders_.push_back(s.as_string());
    const auto& letters = layer->find("letters")->items();
    for (size_t i = 0; i < letters.size(); i++) {
        const json::Value& e = letters[i];
        LetterDef d;
        d.record = uint32_t(e.find("record")->as_int());
        d.sender = uint32_t(e.find("sender")->as_int());
        d.minutes = uint32_t(e.find("minutes")->as_int());
        d.forced = e.find("forced")->as_bool();
        d.text = e.find("text")->as_string();
        if (const json::Value* a = e.find("attachment")) {
            const std::string& kind = a->find("kind")->as_string();
            const json::Value* challenge = a->find("challenge");
            if (kind == "buy") {
                d.attached = Attached::Buy;
            } else if (kind == "money") {
                d.attached = Attached::Money;
                d.value = uint32_t(std::max<int64_t>(a->find("value")->as_int(), 0));
            } else if (kind == "battle" && challenge) {
                d.attached = Attached::Battle;
                d.challenge = challenge->as_string();
            } else if (kind == "digimon") {
                d.attached = Attached::Gift;
            } else {
                d.attached = Attached::Other;
            }
        }
        const uint32_t record = d.record;
        if (!out.letters_.emplace(record, std::move(d)).second) {
            error = "base letters: letters[" + std::to_string(i) + "].record: " + std::to_string(record) + " repeats";
            return std::nullopt;
        }
    }
    for (const json::Value& e : layer->find("prices")->items())
        out.prices_[e.find("species")->as_string()] = uint32_t(e.find("price")->as_int());
    const auto& stages = layer->find("challenge_stages")->items();
    for (size_t r = 0; r < out.stages_.size(); r++) out.stages_[r] = uint32_t(stages[r].as_int());
    for (const json::Value& r : remake->find("left_out")->items()) out.left_out_.push_back(uint32_t(r.as_int()));
    if (const json::Value* gifts = remake->find("gifts"))
        for (size_t i = 0; i < gifts->items().size(); i++) {
            const json::Value& e = gifts->items()[i];
            Gift g{uint32_t(e.find("record")->as_int()), {}, e.find("digimon")->as_string()};
            for (size_t k = 0; k < g.team.size(); k++) g.team[k] = e.find("team")->items()[k].as_string();
            std::sort(g.team.begin(), g.team.end());
            const LetterDef* def = out.letter(g.record);
            if (def && def->attached != Attached::Gift) {
                error = "remake letters: gifts[" + std::to_string(i) + "].record: " + std::to_string(g.record) + " brings no Digimon";
                return std::nullopt;
            }
            out.gifts_.push_back(std::move(g));
        }
    return out;
}

std::optional<MailData> MailData::load(std::string_view base, std::string& error) {
    return load(base, data_file("remake/letters.json"), error);
}

const Gift* MailData::gift_for(std::vector<std::string> team) const {
    std::sort(team.begin(), team.end());
    const auto it = std::find_if(gifts_.begin(), gifts_.end(), [&](const Gift& g) {
        return std::equal(team.begin(), team.end(), g.team.begin(), g.team.end());
    });
    return it != gifts_.end() ? &*it : nullptr;
}
const LetterDef* MailData::letter(uint32_t record) const {
    const auto it = letters_.find(record);
    return it != letters_.end() ? &it->second : nullptr;
}
const std::string& MailData::sender(uint32_t sender) const {
    static const std::string none;
    return sender >= 1 && sender <= senders_.size() ? senders_[sender - 1] : none;
}
bool MailData::left_out(uint32_t record) const {
    return !letter(record) || std::find(left_out_.begin(), left_out_.end(), record) != left_out_.end();
}
uint32_t MailData::price(std::string_view species) const {
    const auto it = prices_.find(species);
    return it != prices_.end() ? it->second : 0;
}
uint32_t MailData::challenge_stage(uint32_t rank) const { return stages_[std::min<size_t>(rank, stages_.size() - 1)]; }

std::vector<Event> play(Farm& f, uint32_t minutes, const GrowthData* growth, const MailData& data,
                        const BattleData& battle) {
    std::vector<Event> out;
    for (uint32_t m = 0; m < minutes; m++) {
        const std::vector<Event> happened = f.step(1, growth);
        out.insert(out.end(), happened.begin(), happened.end());
        Post post{f, data, battle, out};
        post.count_down();
        post.withdraw();
        post.president();
        post.daily();
        post.title_notice();
        post.first_times(happened);
        post.offers();
        post.challenges();
    }
    return out;
}

void back_home(Farm& f, const MailData& data, const BattleData& battle, std::vector<Event>& events) {
    const std::vector<Event> happened = events;
    Post post{f, data, battle, events};
    post.withdraw();
    post.title_offer(happened);  // before the others: it wants an empty box
    post.president();
    post.daily();
    post.title_notice();
    post.first_times(happened);
}

bool owns(const Farm& f, std::string_view species) {
    return std::any_of(f.digimon.begin(), f.digimon.end(), [&](const Digimon& d) { return d.species == species; });
}

bool send_gift(Farm& f, const MailData& data, const std::vector<std::string>& beaten, std::vector<Event>& events) {
    const Gift* gift = data.gift_for(beaten);
    // ov019:0x02115B38: not one that lives here already
    if (!gift || in_box(f, gift->record) || owns(f, gift->digimon)) return false;
    Letter l{gift->record};
    l.species = gift->digimon;
    static const BattleData none;
    return Post{f, data, none, events}.send(std::move(l));
}

int due(const Farm& f, const MailData& data) {
    for (size_t i = 0; i < f.mail.letters.size(); i++) {
        const LetterDef* def = data.letter(f.mail.letters[i].record);
        if (def && def->forced && !f.mail.letters[i].read) return int(i);
    }
    return -1;
}

void read_letter(Farm& f, const MailData&, size_t index) {
    if (index >= f.mail.letters.size()) return;
    Letter& l = f.mail.letters[index];
    l.read = true;
    const bool once = (l.record >= kFirstTold && l.record <= kLastTold) || l.record == kPresidentLetter;
    if (once && !was_told(f, l.record)) f.mail.told.push_back(l.record);
}

LetterRefusal accept_letter(Farm& f, const MailData& data, size_t index, const GrowthData* growth) {
    if (index >= f.mail.letters.size()) return LetterRefusal::NoSuchLetter;
    const Letter l = f.mail.letters[index];
    const LetterDef* def = data.letter(l.record);
    const Attached attached = def ? def->attached : Attached::None;
    if (attached == Attached::Battle) return LetterRefusal::Battle;
    if (attached == Attached::Gift) {
        if (l.species.empty()) return LetterRefusal::Nothing;
        const Species* s = growth ? growth->species().find(l.species) : nullptr;
        if (!s) return LetterRefusal::NoData;
        if (capacity_taken(f, *growth) + s->size > capacity_of(f, *growth)) return LetterRefusal::NoRoom;
        Rng rng{f.rng};
        f.digimon.push_back(arrival(wild_record(*s, *growth, rng), *s));
        f.guide.see(s->id);
        drop_letter(f, index);
        return LetterRefusal::None;
    }
    if (attached == Attached::Buy) {
        if (l.digimon < 0 || size_t(l.digimon) >= f.digimon.size()) return LetterRefusal::Nothing;
        if (f.digimon.size() < 2) return LetterRefusal::LastDigimon;
    } else if (attached != Attached::Money) {
        return LetterRefusal::Nothing;
    }
    const uint32_t paid = attached == Attached::Buy ? l.price : def->value;
    f.money = uint32_t(std::min<uint64_t>(uint64_t(f.money) + paid, kMoneyTop));
    drop_letter(f, index);
    if (attached == Attached::Buy) remove_digimon(f, uint32_t(l.digimon));
    return LetterRefusal::None;
}

bool drop_letter(Farm& f, size_t index) {
    if (index >= f.mail.letters.size()) return false;
    f.mail.letters.erase(f.mail.letters.begin() + ptrdiff_t(index));
    return true;
}

void remove_digimon(Farm& f, uint32_t digimon) {
    if (digimon >= f.digimon.size()) return;
    f.digimon.erase(f.digimon.begin() + ptrdiff_t(digimon));
    std::erase_if(f.waste, [&](const Waste& w) { return w.digimon == int32_t(digimon); });
    for (Waste& w : f.waste)
        if (w.digimon > int32_t(digimon)) w.digimon--;
    std::erase_if(f.mail.letters, [&](const Letter& l) { return l.digimon == int32_t(digimon); });
    for (Letter& l : f.mail.letters)
        if (l.digimon > int32_t(digimon)) l.digimon--;
}

Refusal let_go_refusal(const Farm& f, uint32_t digimon) {
    if (digimon >= f.digimon.size()) return Refusal::NoSuchDigimon;
    return f.digimon.size() < 2 ? Refusal::LastDigimon : Refusal::None;
}

Refusal let_go(Farm& f, uint32_t digimon) {
    const Refusal r = let_go_refusal(f, digimon);
    if (r == Refusal::None) remove_digimon(f, digimon);
    return r;
}

}  // namespace remake::core
