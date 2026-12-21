// The frontend's input (src/app/input.cpp): keyboard to DS buttons, mouse to the touch screen, scripted input.
// SDL's offscreen video driver gives the window and renderer the touch mapping needs; nothing appears on screen.
#include <SDL3/SDL.h>

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <unistd.h>

#include "input.hpp"
#include "ntr/runtime.hpp"
#include "video.hpp"

static int failures = 0;
#define CHECK(cond)                                                                \
    do {                                                                           \
        if (!(cond)) {                                                             \
            std::fprintf(stderr, "%s:%d: CHECK(%s)\n", __FILE__, __LINE__, #cond); \
            failures++;                                                            \
        }                                                                          \
    } while (0)

static SDL_Event key(SDL_EventType type, SDL_Scancode sc, bool repeat = false) {
    SDL_Event e{};
    e.type = type;
    e.key.scancode = sc;
    e.key.down = type == SDL_EVENT_KEY_DOWN;
    e.key.repeat = repeat;
    return e;
}

static SDL_Event mouse(SDL_EventType type, float x, float y) {
    SDL_Event e{};
    e.type = type;
    if (type == SDL_EVENT_MOUSE_MOTION) {
        e.motion.x = x;
        e.motion.y = y;
    } else {
        e.button.button = SDL_BUTTON_LEFT;
        e.button.down = type == SDL_EVENT_MOUSE_BUTTON_DOWN;
        e.button.x = x;
        e.button.y = y;
    }
    return e;
}

static void test_keyboard(const app::Video& video) {
    const struct {
        SDL_Scancode sc;
        uint32_t bit;
    } map[] = {{SDL_SCANCODE_X, ntr::KeyA},          {SDL_SCANCODE_Z, ntr::KeyB},
               {SDL_SCANCODE_S, ntr::KeyX},          {SDL_SCANCODE_A, ntr::KeyY},
               {SDL_SCANCODE_Q, ntr::KeyL},          {SDL_SCANCODE_W, ntr::KeyR},
               {SDL_SCANCODE_RETURN, ntr::KeyStart}, {SDL_SCANCODE_BACKSPACE, ntr::KeySelect},
               {SDL_SCANCODE_RSHIFT, ntr::KeySelect}, {SDL_SCANCODE_UP, ntr::KeyUp},
               {SDL_SCANCODE_DOWN, ntr::KeyDown},    {SDL_SCANCODE_LEFT, ntr::KeyLeft},
               {SDL_SCANCODE_RIGHT, ntr::KeyRight}};
    for (const auto& m : map) {
        app::Input in;
        in.handle(key(SDL_EVENT_KEY_DOWN, m.sc), video);
        CHECK(in.state().keys == m.bit);
        CHECK(in.take_pressed() == m.bit);
        CHECK(in.take_pressed() == 0);  // a press is reported once
        in.handle(key(SDL_EVENT_KEY_UP, m.sc), video);
        CHECK(in.state().keys == 0);
    }
    app::Input in;
    in.handle(key(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_F), video);  // not a DS button
    CHECK(in.state().keys == 0 && in.take_pressed() == 0);
    // Held: auto-repeat is not a new press.
    in.handle(key(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_X), video);
    in.take_pressed();
    in.handle(key(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_X, true), video);
    CHECK(in.state().keys == ntr::KeyA && in.take_pressed() == 0);
    // Two buttons at once.
    in.handle(key(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_UP), video);
    CHECK(in.state().keys == (ntr::KeyA | ntr::KeyUp));
    // A tap shorter than a frame still reaches the game as a press.
    app::Input tap;
    tap.handle(key(SDL_EVENT_KEY_DOWN, SDL_SCANCODE_Z), video);
    tap.handle(key(SDL_EVENT_KEY_UP, SDL_SCANCODE_Z), video);
    CHECK(tap.state().keys == 0 && tap.take_pressed() == ntr::KeyB);
    // Leaving the window releases everything.
    SDL_Event focus{};
    focus.type = SDL_EVENT_WINDOW_FOCUS_LOST;
    in.handle(focus, video);
    CHECK(in.state().keys == 0);
}

// The window is 512 x 768 (scale 2): the bottom screen starts at window y 384.
static void test_touch(const app::Video& video) {
    app::Input in;
    in.handle(mouse(SDL_EVENT_MOUSE_MOTION, 201, 485), video);  // no button
    CHECK(!in.state().touching);
    in.handle(mouse(SDL_EVENT_MOUSE_BUTTON_DOWN, 201, 485), video);
    CHECK(in.state().touching && in.state().x == 100 && in.state().y == 50);
    in.handle(mouse(SDL_EVENT_MOUSE_MOTION, 511, 767), video);  // the corner of the bottom screen
    CHECK(in.state().touching && in.state().x == 255 && in.state().y == 191);
    in.handle(mouse(SDL_EVENT_MOUSE_MOTION, 201, 300), video);  // dragged onto the top screen: stylus lifted
    CHECK(!in.state().touching);
    in.handle(mouse(SDL_EVENT_MOUSE_MOTION, 21, 405), video);   // back on the bottom screen, still held
    CHECK(in.state().touching && in.state().x == 10 && in.state().y == 10);
    in.handle(mouse(SDL_EVENT_MOUSE_BUTTON_UP, 21, 405), video);
    CHECK(!in.state().touching);
    app::Input top;
    top.handle(mouse(SDL_EVENT_MOUSE_BUTTON_DOWN, 201, 100), video);  // a click on the top screen is not a touch
    CHECK(!top.state().touching);
}

static std::string write_temp(const std::string& text) {
    const auto p = std::filesystem::temp_directory_path() / ("dwc_input_" + std::to_string(getpid()) + ".txt");
    std::ofstream(p) << text;
    return p.string();
}

static void test_script() {
    app::InputScript s;
    std::string error;
    const std::string path = write_temp("# title\n3000 6 TOUCH 128 90\n\n10 2 A B   # two keys\n12 1 START\n");
    CHECK(s.load(path, error));
    CHECK(error.empty());
    CHECK(s.at(9).keys == 0 && !s.at(9).touching);
    CHECK(s.at(10).keys == (ntr::KeyA | ntr::KeyB) && s.at(11).keys == (ntr::KeyA | ntr::KeyB));
    CHECK(s.at(12).keys == ntr::KeyStart);  // held during frames N .. N + hold - 1
    CHECK(s.at(13).keys == 0);
    CHECK(!s.at(2999).touching);
    CHECK(s.at(3000).touching && s.at(3000).x == 128 && s.at(3000).y == 90);
    CHECK(s.at(3005).touching && !s.at(3006).touching);
    std::filesystem::remove(path);
    // A second file continues the route: its events add to the first's.
    const std::string more = write_temp("12 1 X\n20 1 Y\n");
    CHECK(s.load(more, error));
    CHECK(s.at(12).keys == (ntr::KeyStart | ntr::KeyX) && s.at(20).keys == ntr::KeyY);
    CHECK(s.at(3000).touching);
    std::filesystem::remove(more);

    const struct {
        const char* text;
        const char* says;
    } bad[] = {{"5 1 JUMP\n", ":1: unknown key JUMP"},
               {"\n5 1 TOUCH 300 10\n", ":2: TOUCH needs"},
               {"5 A\n", ":1: expected"},
               {"5 0 A\n", ":1: expected"}};
    for (const auto& b : bad) {
        app::InputScript t;
        std::string err;
        const std::string p = write_temp(b.text);
        CHECK(!t.load(p, err));
        CHECK(err.find(b.says) != std::string::npos);
        if (err.find(b.says) == std::string::npos) std::fprintf(stderr, "  got: %s\n", err.c_str());
        std::filesystem::remove(p);
    }
    app::InputScript none;
    CHECK(!none.load("/nonexistent/script.txt", error));
}

// DRAG: the stylus moves in a straight line from the first point to the second over the hold frames.
static void test_drag() {
    app::InputScript s;
    std::string error;
    const std::string path = write_temp("100 5 DRAG 10 20 50 100\n200 3 DRAG 90 10 80 10\n");
    CHECK(s.load(path, error));
    std::filesystem::remove(path);
    CHECK(!s.at(99).touching && !s.at(105).touching);
    const int want[5][2] = {{10, 20}, {20, 40}, {30, 60}, {40, 80}, {50, 100}};
    for (int i = 0; i < 5; i++) {
        const app::DsInput in = s.at(100 + i);
        CHECK(in.touching && in.x == want[i][0] && in.y == want[i][1]);
        if (in.x != want[i][0] || in.y != want[i][1]) std::fprintf(stderr, "  frame %d: %d,%d\n", 100 + i, in.x, in.y);
    }
    CHECK(s.at(200).x == 90 && s.at(201).x == 85 && s.at(202).x == 80 && s.at(201).y == 10);  // backwards too
    CHECK(s.at(100).keys == 0);

    const struct {
        const char* text;
        const char* says;
    } bad[] = {{"5 1 DRAG 1 1 2 2\n", ":1: DRAG needs"}, {"5 4 DRAG 1 1 300 2\n", ":1: DRAG needs"},
               {"5 4 DRAG 1 1 2\n", ":1: DRAG needs"}};
    for (const auto& b : bad) {
        app::InputScript t;
        std::string err;
        const std::string p = write_temp(b.text);
        CHECK(!t.load(p, err));
        CHECK(err.find(b.says) != std::string::npos);
        if (err.find(b.says) == std::string::npos) std::fprintf(stderr, "  got: %s\n", err.c_str());
        std::filesystem::remove(p);
    }
}

int main() {
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "offscreen");
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    {
        app::Video video;
        std::string error;
        if (!video.open(2, error)) {
            std::fprintf(stderr, "%s\n", error.c_str());
            return 1;
        }
        test_keyboard(video);
        test_touch(video);
    }
    SDL_Quit();
    test_script();
    test_drag();
    if (failures) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("app input: ok\n");
    return 0;
}
