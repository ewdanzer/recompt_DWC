// The recompiled game (libydie_game.so, built from the player's own ROM): loads it and hands it the runtime's services.
#pragma once
#include <filesystem>
#include <string>

#include "ntr/runtime.hpp"

namespace ydie {

class GameModule {
public:
    // The module stays loaded for the rest of the process (the runtime keeps pointers into it).
    bool load(const std::filesystem::path& path, std::string& error);
    const ntr::GameCode& code() const { return code_; }

private:
    ntr::GameCode code_;
};

}  // namespace ydie
