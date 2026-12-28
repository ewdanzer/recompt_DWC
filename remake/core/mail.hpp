// The letters (docs/desenho-remake-cartas.md; docs/rom-facts.md, "Cartas (`ov018`)"): the box of four, who writes and
// when (tips, seasons, title days, first times, offers to buy, challenges, the President), and answering them. The
// farm's own rules do not change: `play` runs Farm::step a minute at a time and the letters after each one.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "battle_data.hpp"
#include "farm.hpp"
#include "growth_data.hpp"

namespace remake::core {

inline constexpr size_t kMailBox = 4;  // arm9:0x0208B73C: a fifth letter is lost
inline constexpr uint32_t kPresidentLetter = 173, kRematchLetter = 174;
inline constexpr uint32_t kStressedAt = 90;  // ov018:0x0212DB38 (+0x404)

enum class Attached : uint8_t { None, Money, Buy, Battle, Gift, Other };  // Other: what the remake has no use for

struct LetterDef {
    uint32_t record = 0, sender = 0, minutes = 0;
    bool forced = false;
    std::string text;  // "[4]" the amount, "[5]" the Digimon's name
    Attached attached = Attached::None;
    uint32_t value = 0;     // Money: the amount
    std::string challenge;  // Battle
};

// A famous team and what beating it brings (docs/desenho-remake-cartas.md, "Presente por vencer um time famoso").
struct Gift {
    uint32_t record = 0;               // the letter
    std::array<std::string, 3> team;   // the species, sorted
    std::string digimon;               // the species given
};

class MailData {
public:
    // The base layer (letters.schema.json) and the records the remake leaves out (letter_rules.schema.json). nullopt
    // and `error` ("base letters: empty", "base letters: letters[4].record: 3 repeats") when anything fails.
    static std::optional<MailData> load(std::string_view base, std::string_view rules, std::string& error);
    // The same with the compiled-in remake/data/remake/letters.json.
    static std::optional<MailData> load(std::string_view base, std::string& error);

    const std::vector<Gift>& gifts() const { return gifts_; }
    const Gift* gift_for(std::vector<std::string> team) const;  // whatever the order; nullptr: not a famous team
    const LetterDef* letter(uint32_t record) const;  // nullptr: not in the layer
    const std::string& sender(uint32_t sender) const;  // "" for 0 and past the last
    bool left_out(uint32_t record) const;            // unknown records too
    uint32_t price(std::string_view species) const;  // 0 when unknown
    uint32_t challenge_stage(uint32_t rank) const;   // the last one past the table

private:
    std::map<uint32_t, LetterDef> letters_;
    std::vector<std::string> senders_;
    std::vector<uint32_t> left_out_;
    std::vector<Gift> gifts_;
    std::map<std::string, uint32_t, std::less<>> prices_;
    std::array<uint32_t, 10> stages_{};
};

// Plays `minutes` at the base: Farm::step's events, and a Letter event for each one that arrives, in the order they
// happened.
std::vector<Event> play(Farm&, uint32_t minutes, const GrowthData*, const MailData&, const BattleData&);
// Back at the base after a battle or a hunt, with the `events` it brought (the letters are added to them): the day's
// letter, the title notice, the first times, the offer after a title and the President's. The time away does not run
// the letters' (invented: docs/desenho-remake-cartas.md, "Regras do remake").
void back_home(Farm&, const MailData&, const BattleData&, std::vector<Event>& events);

bool owns(const Farm&, std::string_view species);  // one of it lives on the farm
// A friend's battle was won against `beaten`: a famous team sends its Digimon by letter (ov019:0x02115C90). false, and
// nothing changes: not one of them, its Digimon lives on the farm already, its letter waits, or the box is full.
bool send_gift(Farm&, const MailData&, const std::vector<std::string>& beaten, std::vector<Event>& events);

int due(const Farm&, const MailData&);  // the letter that opens by itself and has not yet; -1 without one
// Marks it read; a first-time letter or the President's does not come again (arm9:0x0208CAA4).
void read_letter(Farm&, const MailData&, size_t index);

enum class LetterRefusal { None, NoSuchLetter, Nothing, LastDigimon, Battle, NoRoom, NoData };
// Takes the money, or sells the Digimon (arm9:0x0208BA54), and the letter goes. Nothing: it carries nothing to accept.
// LastDigimon: the farm's only one is not sold (invented). Battle: a challenge is accepted by fighting it (titles.hpp
// challenge_offer); nothing changes here.
// A gift joins the farm as a caught one does; NoRoom: it does not fit, and the letter waits. NoData: no growth data, or
// the species is not in it.
LetterRefusal accept_letter(Farm&, const MailData&, size_t index, const GrowthData* = nullptr);
bool drop_letter(Farm&, size_t index);  // refused or done with; false: no such letter
// Takes a Digimon off the farm: its waste and the offers for it go, the indexes past it move down.
void remove_digimon(Farm&, uint32_t digimon);
// The player lets it go, for nothing: NoSuchDigimon, or LastDigimon when it is the farm's only one.
Refusal let_go(Farm&, uint32_t digimon);
Refusal let_go_refusal(const Farm&, uint32_t digimon);  // let_go's, without doing it

}  // namespace remake::core
