// What the player presses: the keyboard as the DS buttons, the mouse as the touch screen; and scripted input (tests).
#pragma once
#include <SDL3/SDL.h>

#include <cstdint>
#include <string>
#include <vector>

namespace app {

class Video;

// The DS input for one frame.
struct DsInput {
    uint32_t keys = 0;  // ntr::Key bits held
    bool touching = false;
    int x = 0, y = 0;   // bottom-screen point while touching
};

class Input {
public:
    // Takes one SDL event (keys and mouse); others are ignored.
    void handle(const SDL_Event& e, const Video& video);
    DsInput state() const { return state_; }
    // Keys that went down since the last call, even if already released (taps shorter than a frame).
    uint32_t take_pressed();

private:
    DsInput state_;
    uint32_t pressed_ = 0;
    bool mouse_down_ = false;
};

// Scripted input, the format of tools/capture (tests/scenarios/*.txt), one event per line, '#' starts a comment:
//   <frame> <hold> KEY [KEY...]      keys: A B SELECT START RIGHT LEFT UP DOWN R L X Y
//   <frame> <hold> TOUCH <x> <y>     bottom-screen coordinates, 0..255 / 0..191
//   <frame> <hold> DRAG <x0> <y0> <x1> <y1>   the stylus moves in a straight line from (x0, y0) on frame N to (x1, y1)
//                                             on the last held frame (hold >= 2)
// An event for frame N is held during frames N .. N + hold - 1. Loading several files adds their events up.
class InputScript {
public:
    bool load(const std::string& path, std::string& error);
    // One line of it. A blank line or a comment is fine and adds nothing.
    bool add(std::string line, std::string& error);
    DsInput at(uint64_t frame) const;

private:
    struct Event {
        uint64_t frame = 0, hold = 1;
        uint32_t keys = 0;
        bool touch = false;
        int x = 0, y = 0;
        bool drag = false;
        int x1 = 0, y1 = 0;  // DRAG: where the stylus ends
    };
    std::vector<Event> events_;
};

// The keys the frontend uses, for --help.
const char* key_help();

}  // namespace app
