// The game's text lists (ui/txt/*_txt.dat; docs/rom-facts.md, "Treino"): "utf-16<>\n", the count and "<>\n", then
// UTF-16LE entries split by the bytes "<>\n". Read from the player's ROM; nothing of it is in the repository.
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include "ntr/rom.hpp"

namespace remake::rom {

// The entries as UTF-8, in order; a 0x1B escape and the character after it are kept as they are. Throws when the
// file is missing or not in this format.
std::vector<std::string> read_game_text(const ntr::Rom&, std::string_view path);
// The same from the file's bytes (for the tests).
std::vector<std::string> decode_game_text(const std::vector<uint8_t>& bytes);

}  // namespace remake::rom
