#include "input.hpp"

#include <algorithm>
#include <fstream>
#include <sstream>

#include "ntr/runtime.hpp"
#include "video.hpp"

namespace app {

namespace {

uint32_t key_for(SDL_Scancode sc) {
    switch (sc) {
    case SDL_SCANCODE_X: return ntr::KeyA;
    case SDL_SCANCODE_Z: return ntr::KeyB;
    case SDL_SCANCODE_S: return ntr::KeyX;
    case SDL_SCANCODE_A: return ntr::KeyY;
    case SDL_SCANCODE_Q: return ntr::KeyL;
    case SDL_SCANCODE_W: return ntr::KeyR;
    case SDL_SCANCODE_RETURN: return ntr::KeyStart;
    case SDL_SCANCODE_RSHIFT:
    case SDL_SCANCODE_BACKSPACE: return ntr::KeySelect;
    case SDL_SCANCODE_UP: return ntr::KeyUp;
    case SDL_SCANCODE_DOWN: return ntr::KeyDown;
    case SDL_SCANCODE_LEFT: return ntr::KeyLeft;
    case SDL_SCANCODE_RIGHT: return ntr::KeyRight;
    default: return 0;
    }
}

uint32_t key_named(const std::string& w) {
    static const struct {
        const char* name;
        uint32_t bit;
    } kNames[] = {{"A", ntr::KeyA},         {"B", ntr::KeyB},       {"SELECT", ntr::KeySelect}, {"START", ntr::KeyStart},
                  {"RIGHT", ntr::KeyRight}, {"LEFT", ntr::KeyLeft}, {"UP", ntr::KeyUp},         {"DOWN", ntr::KeyDown},
                  {"R", ntr::KeyR},         {"L", ntr::KeyL},       {"X", ntr::KeyX},           {"Y", ntr::KeyY}};
    for (const auto& k : kNames)
        if (w == k.name) return k.bit;
    return 0;
}

}  // namespace

const char* key_help() {
    return "  keys: arrows = D-pad, X = A, Z = B, S = X, A = Y, Q = L, W = R, Enter = Start, Right Shift/Backspace = Select\n"
           "        mouse on the bottom screen = touch, Esc = quit\n";
}

void Input::handle(const SDL_Event& e, const Video& video) {
    switch (e.type) {
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP: {
        const uint32_t bit = key_for(e.key.scancode);
        if (!bit) break;
        if (e.type == SDL_EVENT_KEY_DOWN) {
            if (!e.key.repeat) pressed_ |= bit;
            state_.keys |= bit;
        } else {
            state_.keys &= ~bit;
        }
        break;
    }
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
    case SDL_EVENT_MOUSE_MOTION: {
        if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN && e.button.button == SDL_BUTTON_LEFT) mouse_down_ = true;
        if (e.type == SDL_EVENT_MOUSE_BUTTON_UP && e.button.button == SDL_BUTTON_LEFT) mouse_down_ = false;
        const float wx = e.type == SDL_EVENT_MOUSE_MOTION ? e.motion.x : e.button.x;
        const float wy = e.type == SDL_EVENT_MOUSE_MOTION ? e.motion.y : e.button.y;
        int x = 0, y = 0;
        // A drag that leaves the bottom screen lifts the stylus.
        state_.touching = mouse_down_ && video.to_touch(wx, wy, x, y);
        if (state_.touching) state_.x = x, state_.y = y;
        break;
    }
    case SDL_EVENT_WINDOW_FOCUS_LOST:
        state_ = {};
        mouse_down_ = false;
        break;
    default:
        break;
    }
}

uint32_t Input::take_pressed() {
    const uint32_t p = pressed_;
    pressed_ = 0;
    return p;
}

bool InputScript::load(const std::string& path, std::string& error) {
    std::ifstream f(path);
    if (!f) {
        error = "cannot read " + path;
        return false;
    }
    std::string line;
    int lineno = 0;
    while (std::getline(f, line)) {
        lineno++;
        if (auto hash = line.find('#'); hash != std::string::npos) line.erase(hash);
        std::istringstream ss(line);
        Event ev;
        if (!(ss >> ev.frame)) continue;
        std::string word;
        if (!(ss >> ev.hold) || !(ss >> word) || ev.hold == 0) {
            error = path + ":" + std::to_string(lineno) + ": expected '<frame> <hold> KEY...' or '<frame> <hold> TOUCH x y'";
            return false;
        }
        if (word == "DRAG") {
            ev.touch = ev.drag = true;
            if (!(ss >> ev.x >> ev.y >> ev.x1 >> ev.y1) || ev.hold < 2 || std::max(ev.x, ev.x1) > 255 ||
                std::max(ev.y, ev.y1) > 191 || std::min({ev.x, ev.y, ev.x1, ev.y1}) < 0) {
                error = path + ":" + std::to_string(lineno) + ": DRAG needs a hold of 2 or more and x0 y0 x1 y1 within 0..255 / 0..191";
                return false;
            }
        } else if (word == "TOUCH") {
            ev.touch = true;
            if (!(ss >> ev.x >> ev.y) || ev.x < 0 || ev.x > 255 || ev.y < 0 || ev.y > 191) {
                error = path + ":" + std::to_string(lineno) + ": TOUCH needs x 0..255 and y 0..191";
                return false;
            }
        } else {
            do {
                const uint32_t bit = key_named(word);
                if (!bit) {
                    error = path + ":" + std::to_string(lineno) + ": unknown key " + word;
                    return false;
                }
                ev.keys |= bit;
            } while (ss >> word);
        }
        events_.push_back(ev);
    }
    return true;
}

DsInput InputScript::at(uint64_t frame) const {
    DsInput in;
    for (const Event& ev : events_) {
        if (frame < ev.frame || frame >= ev.frame + ev.hold) continue;
        in.keys |= ev.keys;
        if (ev.touch) in.touching = true, in.x = ev.x, in.y = ev.y;
        if (ev.drag) {
            // The same integer steps as tools/capture, so both replay the same stylus positions.
            const int t = int(frame - ev.frame), n = int(ev.hold - 1);
            in.x = ev.x + (ev.x1 - ev.x) * t / n;
            in.y = ev.y + (ev.y1 - ev.y) * t / n;
        }
    }
    return in;
}

}  // namespace app
