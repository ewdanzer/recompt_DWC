// dwc-native driven by another program (--control): commands on standard input, one per line, each answered by one
// line on standard output that starts with "> ". The game stands still while it waits for a command.
//   run <n>                    go on for n frames; the answer comes when they are done: "> frame <number>"
//   <frame> <hold> KEY...      an input event, as in a script (input.hpp), for a frame still to come
//   read <address> <bytes>     main RAM, as hex digits (address in hex)
//   write <address> <word>     changes a word of it (both in hex)
//   shot <file>                both screens, PNG
// The end of standard input ends the game. A command that cannot be done is answered by "> error: ...".
#pragma once
#include <cstdint>
#include <span>

#include "input.hpp"
#include "ntr/runtime.hpp"

namespace app {

class Control {
public:
    // After each frame: takes commands until one lets the game go on. False: there are no more.
    bool step(uint64_t frame, const ntr::Frame& picture, std::span<uint8_t> ram, InputScript& script);

private:
    uint64_t resume_at_ = 0;  // the frame after which to take the next command
};

}  // namespace app
