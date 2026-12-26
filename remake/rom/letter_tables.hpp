// The letters of the ARM9 image (docs/rom-facts.md, "Cartas (`ov018`)"): the records, their attachments, the senders,
// the species' base prices and the stage a challenge asks at each rank. Read from the player's ROM; nothing of it is in
// the repository.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "ntr/rom.hpp"
#include "species_table.hpp"

namespace remake::rom {

struct Attachment {  // arm9:0x020F2E6C
    enum Kind : uint32_t { Buy, Battle, Digimon, Item, Money, Food } kind = Buy;
    int32_t value = 0, value2 = 0;  // Battle: the battle's record and its prize
};
struct LetterRecord {  // arm9:0x020F1B94
    uint32_t index = 0, sender = 0, minutes = 0;
    bool forced = false;
    std::string text;  // its line breaks as spaces; "[4]" the amount, "[5]" the Digimon's name
    std::optional<Attachment> attachment;
};
struct LetterTables {
    std::vector<std::string> senders;  // 1..12, from 0
    std::vector<LetterRecord> letters;
    std::vector<uint32_t> prices;                  // by species index
    std::array<uint32_t, 10> challenge_stages{};  // by rank
};

std::vector<Attachment> read_attachments(const ntr::Rom&);
LetterTables read_letters(const ntr::Rom&, const std::vector<SpeciesEntry>&);
std::string letters_layer_json(const LetterTables&, const std::vector<SpeciesEntry>&);

// A game text on one line: its "\n" (two characters) and the "\" before a space as one space.
std::string one_line(const std::string&);

}  // namespace remake::rom
