// The cartridge's save on disk.
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace app {

class SaveFile {
public:
    // Reads the save at `path`, or starts an empty one if nothing is there. False if what is there cannot be read or
    // could not be written later: better to stop before the game starts than to lose what the player saves in it.
    bool open(const std::filesystem::path& path, std::string& error);

    // Replaces the save; false if that failed, with the old one still in place. The game calls for this once per page
    // it writes to the save chip, so a save is a few dozen of them.
    bool write(const uint8_t* data, size_t size, std::string& error);

    const std::filesystem::path& path() const { return path_; }  // symbolic links followed
    const std::vector<uint8_t>& data() const { return data_; }
    // False if the file is something else than a save of this game. The game will start a new one in its place; the
    // first write moves the file to <name>.bak.
    bool known() const { return known_; }

private:
    std::filesystem::path path_;
    std::vector<uint8_t> data_;
    bool known_ = true;
};

}  // namespace app
