// The game's sound for the remake, as files (docs/desenho-remake-som.md, "O extrator"): every song of the ROM played
// once into a QOA file with its loop, every effect and stream as recorded, and an index that names them and says which
// song and effect goes where. Only the player's machine ever holds them.
#pragma once

#include <cstddef>
#include <filesystem>

#include "ntr/rom.hpp"

namespace remake::rom {

inline constexpr int kAudioExtractor = 1;  // the format of audio/: Godot's RomCache.AUDIO_FORMAT

// Writes <dir>/<ID>.qoa and, last of all and by a rename, <dir>/index.json: a folder with an index is whole. Throws.
// Returns how many tracks there are.
size_t write_audio(const ntr::Rom& rom, const std::filesystem::path& dir);

}  // namespace remake::rom
