// The browser version's engine: the ROM check, the recompiler and the runtime, for engine.mjs. Nothing of the game is
// in here: its code is recompiled from the player's ROM, in the player's browser.
#include <emscripten.h>

#include <algorithm>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "known_rom.hpp"
#include "ntr/flat.hpp"
#include "ntr/rom.hpp"
#include "ntr/runtime.hpp"
#include "recomp/wasm.hpp"
#include "ydie_hooks.hpp"

namespace {

constexpr int kScreenPixels = 256 * 192;
constexpr const char* kConfigDir = "/ydie";  // config/ydie, embedded (CMakeLists.txt)
// The hooks of config/ydie/hooks.txt.
constexpr const char* kHooks[] = {"ydie_os_irq_handler", "ntr_nitro_save_context", "ntr_nitro_load_context",
                                  "ntr_nitro_init_context"};

class Host final : public ntr::Host {
public:
    std::vector<uint32_t> screens = std::vector<uint32_t>(kScreenPixels * 2, 0xFF000000u);  // RGBA bytes, top then bottom
    std::vector<int16_t> audio;    // of the last run_frame, stereo
    std::vector<uint8_t> save;     // what the game saved last
    uint32_t saves = 0, frames = 0;
    uint64_t interpreted = 0, cycles = 0, halted = 0;
    bool testing = false;
    std::vector<uint64_t> hashes;  // testing: of each frame of the last run_frame, the picture's and the state's
    uint32_t keys = 0, pressed = 0;
    int touch_x = -1, touch_y = 0;
    ntr::Runtime* runtime = nullptr;

    void send_input() {
        runtime->set_buttons(keys, pressed);
        pressed = 0;
        if (touch_x >= 0) runtime->touch(touch_x, touch_y);
        else runtime->release_touch();
    }

    bool on_frame(const ntr::Frame& f) override {
        frames++;
        interpreted += f.interp_steps;
        cycles += f.cycles;
        halted += f.halted_cycles;
        for (int s = 0; s < 2; s++) {
            const uint32_t* in = s ? f.bottom : f.top;  // 0xAARRGGBB
            uint32_t* out = screens.data() + s * kScreenPixels;
            for (int i = 0; in && i < kScreenPixels; i++) {
                const uint32_t p = in[i];
                out[i] = 0xFF000000u | (p & 0x0000FF00u) | (p & 0xFF) << 16 | ((p >> 16) & 0xFF);
            }
        }
        if (testing) {
            hashes.push_back(picture_hash());
            hashes.push_back(f.state_hash);
        }
        send_input();
        return true;
    }
    // As dwc-native --frame-hash writes it (src/app/video.cpp).
    uint64_t picture_hash() const {
        uint64_t h = 0xcbf29ce484222325ull;
        for (uint32_t p : screens)
            for (int shift : {0, 8, 16}) {
                h ^= (p >> shift) & 0xFF;
                h *= 0x100000001b3ull;
            }
        return h;
    }
    void on_audio(const int16_t* samples, size_t n) override { audio.insert(audio.end(), samples, samples + n * 2); }
    void on_save(const uint8_t* data, size_t size) override {
        save.assign(data, data + size);
        saves++;
    }
};

std::vector<uint8_t> g_rom, g_blob, g_save;
std::string g_message;
recomp::WasmGame g_game;
std::unique_ptr<ntr::FlatGame> g_code;
std::unique_ptr<Host> g_host;
std::unique_ptr<ntr::Runtime> g_runtime;

recomp::WasmEnv environment(uint32_t table_base) {
    recomp::WasmEnv env = ntr::flat_env();
    env.table_base = table_base;
    for (const char* name : kHooks) env.hooks[name] = uint32_t(reinterpret_cast<uintptr_t>(ydie::find_hook(name)));
    return env;
}

// Runs `f`; what goes wrong in it is left in web_message().
template <typename F>
int guarded(F f) {
    try {
        return f();
    } catch (const std::exception& e) {
        g_message = e.what();
        return -1;
    }
}

}  // namespace

extern "C" {

EMSCRIPTEN_KEEPALIVE const char* web_message() { return g_message.c_str(); }

// ---- the ROM ----

EMSCRIPTEN_KEEPALIVE uint8_t* web_rom_buffer(size_t size) {
    g_rom.assign(size, 0);
    return g_rom.data();
}
// 1: the known dump, 2: another dump with the same code, 0: something else (web_message says what).
EMSCRIPTEN_KEEPALIVE int web_check_rom() {
    try {
        const ydie::RomCheck check = ydie::check_rom(ntr::Rom::from_bytes(g_rom));
        g_message = check.message;
        return check.match == ydie::RomMatch::Exact ? 1 : check.ok() ? 2 : 0;
    } catch (const ntr::RomError& e) {
        g_message = e.what();
        return 0;
    }
}

// ---- the game's code ----

// Recompiles the game in the ROM buffer for a table with `table_base` entries already: what web_blob() then holds.
EMSCRIPTEN_KEEPALIVE int web_recompile(uint32_t table_base) {
    return guarded([&] {
        recomp::Program program = recomp::load_program(ntr::Rom::from_bytes(g_rom));
        recomp::load_regions(program, kConfigDir);
        program.config = recomp::load_config(program, kConfigDir);
        g_blob = recomp::emit_wasm(program, recomp::analyze(program), environment(table_base)).save();
        return 1;
    });
}
EMSCRIPTEN_KEEPALIVE uint8_t* web_blob() { return g_blob.data(); }
EMSCRIPTEN_KEEPALIVE size_t web_blob_size() { return g_blob.size(); }
EMSCRIPTEN_KEEPALIVE uint8_t* web_blob_buffer(size_t size) {
    g_blob.assign(size, 0);
    return g_blob.data();
}
// Takes what is in web_blob(), from web_recompile or kept from an earlier visit, apart.
EMSCRIPTEN_KEEPALIVE int web_load_code(uint32_t table_base) {
    return guarded([&] {
        if (!recomp::WasmGame::load(g_blob.data(), g_blob.size(), g_game)) {
            g_message = "the kept game code is damaged";
            return 0;
        }
        g_blob = {};
        g_code = std::make_unique<ntr::FlatGame>(g_game, table_base);
        return 1;
    });
}
EMSCRIPTEN_KEEPALIVE const uint8_t* web_module() { return g_game.module.data(); }
EMSCRIPTEN_KEEPALIVE size_t web_module_size() { return g_game.module.size(); }
EMSCRIPTEN_KEEPALIVE uint32_t web_function_count() { return g_game.function_count; }
EMSCRIPTEN_KEEPALIVE void web_forget_module() { g_game = {}; }  // once it is compiled
EMSCRIPTEN_KEEPALIVE uint32_t web_import(uint32_t i) { return ntr::flat_import(i); }

// ---- playing ----

EMSCRIPTEN_KEEPALIVE uint8_t* web_save_buffer(size_t size) {
    g_save.assign(size, 0);
    return g_save.data();
}
// Starts the game in the ROM buffer (which it takes) with the save in the save buffer. `testing`: input a frame ahead,
// as the native program's scripts give it, and state hashes.
EMSCRIPTEN_KEEPALIVE int web_start(int year, int month, int day, int hour, int minute, int second, int testing) {
    return guarded([&] {
        g_runtime.reset();
        g_host = std::make_unique<Host>();
        g_host->testing = testing;
        ntr::RuntimeOptions options;
        options.save_data = std::move(g_save);
        options.clock = {year, month, day, hour, minute, second};
        options.cpu_speed = 1;
        options.fast_cart = false;
        options.internet = false;
        options.frame_hash = testing;
        options.late_input = !testing;
        options.video.threaded = false;
        g_runtime = ntr::Runtime::create(std::move(g_rom), g_code->code(), *g_host, std::move(options));
        g_host->runtime = g_runtime.get();
        g_rom = {};
        g_save = {};
        return 1;
    });
}
EMSCRIPTEN_KEEPALIVE void web_stop() {
    g_runtime.reset();
    g_host.reset();
}
// touch_x < 0: not touching. `pressed`: buttons that went down since the last call, even if they are up again.
EMSCRIPTEN_KEEPALIVE void web_input(uint32_t keys, uint32_t pressed, int touch_x, int touch_y) {
    g_host->keys = keys;
    g_host->pressed |= pressed;
    g_host->touch_x = touch_x;
    g_host->touch_y = touch_y;
}
// Runs one frame, or more if one memory access takes longer (a DMA that stops the CPU); -1: the game cannot go on
// (web_message says why).
EMSCRIPTEN_KEEPALIVE int web_run_frame(int live) {
    return guarded([&] {
        g_host->audio.clear();
        g_host->hashes.clear();
        if (live) g_host->send_input();
        return int(g_runtime->run_frame());
    });
}
EMSCRIPTEN_KEEPALIVE const uint32_t* web_screens() { return g_host->screens.data(); }
EMSCRIPTEN_KEEPALIVE const int16_t* web_audio() { return g_host->audio.data(); }
EMSCRIPTEN_KEEPALIVE size_t web_audio_frames() { return g_host->audio.size() / 2; }
EMSCRIPTEN_KEEPALIVE uint32_t web_saves() { return g_host->saves; }
EMSCRIPTEN_KEEPALIVE const uint8_t* web_save() { return g_host->save.data(); }
EMSCRIPTEN_KEEPALIVE size_t web_save_size() { return g_host->save.size(); }

// ---- tests ----

EMSCRIPTEN_KEEPALIVE uint32_t web_frames() { return g_host->frames; }
EMSCRIPTEN_KEEPALIVE double web_interpreted() { return double(g_host->interpreted); }
EMSCRIPTEN_KEEPALIVE double web_cycles() { return double(g_host->cycles); }
EMSCRIPTEN_KEEPALIVE double web_halted() { return double(g_host->halted); }
EMSCRIPTEN_KEEPALIVE const uint64_t* web_hashes() { return g_host->hashes.data(); }

}  // extern "C"
