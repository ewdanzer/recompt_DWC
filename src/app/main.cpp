// dwc-native: Digimon World Championship (USA) on Linux, its ARM9 code recompiled from your ROM (libydie_game.so).
#include <SDL3/SDL.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "audio.hpp"
#include "clock.hpp"
#include "control.hpp"
#include "game_module.hpp"
#include "input.hpp"
#include "known_rom.hpp"
#include "ntr/runtime.hpp"
#include "save.hpp"
#include "video.hpp"

namespace {

constexpr double kFrameSeconds = 560190.0 / 33513982.0;  // one DS frame (59.8261 Hz)

struct Options {
    std::string rom;
    std::string game_module;  // default: libydie_game.so next to the program
    std::string save;         // default: the ROM's path with .sav
    bool no_save = false;
    int scale = 2;
    bool headless = false;
    bool unpaced = false;
    uint64_t exit_after = 0;
    std::multimap<uint64_t, std::string> shots;  // frame -> PNG path
    std::string frame_hash;
    std::string audio_out;
    std::vector<std::string> input_scripts;  // their events add up
    bool control = false;                    // commands on standard input (control.hpp)
    std::optional<ntr::ClockTime> clock;     // default: the PC's local time, or a fixed one for tests
    // The DS's own clock and cartridge speed by default, so that a run matches melonDS frame for frame (golden/).
    int cpu_speed = 1;
    bool fast_cart = false;
    bool trace_calls = false;
    bool perf = false;
    uint32_t watch_write = 0;
    std::vector<std::pair<uint64_t, std::string>> ram_dumps;  // frame -> file
};

void usage(FILE* out) {
    std::fprintf(out,
                 "usage: dwc-native <rom.nds> [options]\n"
                 "  --scale N                  window size in DS pixels (default 2)\n"
                 "  --save FILE | --no-save    the cartridge save (default: the ROM's path with .sav)\n"
                 "  --game-module FILE         the recompiled game (default: libydie_game.so next to the program)\n"
                 "  --cpu-speed 1|2|4          ARM9 clock multiplier (default 1, the DS's own speed)\n"
                 "  --fast-cart                instant cartridge reads (shorter loading; the DS reads at the card's speed)\n"
                 "  --rtc YYYY-MM-DDTHH:MM:SS  the DS's clock at power-on (default: the PC's local time, or\n"
                 "                             2000-01-01T00:00:00 with --headless or --input, so that runs repeat)\n"
                 "testing:\n"
                 "  --headless                 no window, no sound, no pacing; no save unless --save is given\n"
                 "  --unpaced                  run as fast as possible\n"
                 "  --exit-after-frames N      quit after N frames\n"
                 "  --screenshot-at N FILE     both screens, 256x384 PNG, after frame N (repeatable)\n"
                 "  --frame-hash FILE          one 'frame picture_hash state_hash' line per frame\n"
                 "  --audio-out FILE           the sound as a 48 kHz WAV file, whole even if a sound device would skip\n"
                 "  --input FILE               scripted keys and touch (format of tools/capture; repeatable)\n"
                 "  --control                  commands on standard input: run, read, write, shot, input (src/app/control.hpp)\n"
                 "  --trace-calls --perf       runtime logs\n"
                 "  --watch-write ADDR         log every guest write to this word (hex), with registers and stack\n"
                 "  --ram-dump N FILE          the 4 MB main RAM after frame N (repeatable)\n"
                 "%s",
                 app::key_help());
}

bool parse(int argc, char** argv, Options& o) {
    for (int i = 1; i < argc; i++) {
        const std::string a = argv[i];
        auto value = [&](std::string& out) {
            if (i + 1 >= argc) return false;
            out = argv[++i];
            return true;
        };
        auto number = [&](uint64_t& out) {
            std::string v;
            if (!value(v)) return false;
            char* end = nullptr;
            out = std::strtoull(v.c_str(), &end, 10);
            return end && *end == 0 && !v.empty();
        };
        uint64_t n = 0;
        std::string s;
        if (a == "--help" || a == "-h") {
            usage(stdout);
            std::exit(0);
        } else if (a == "--scale" && number(n) && n >= 1 && n <= 16) o.scale = int(n);
        else if (a == "--save" && value(o.save)) {
        } else if (a == "--no-save") o.no_save = true;
        else if (a == "--game-module" && value(o.game_module)) {
        } else if (a == "--cpu-speed" && number(n) && (n == 1 || n == 2 || n == 4)) o.cpu_speed = int(n);
        else if (a == "--fast-cart") o.fast_cart = true;
        else if (a == "--headless") o.headless = true;
        else if (a == "--unpaced") o.unpaced = true;
        else if (a == "--exit-after-frames" && number(n) && n > 0) o.exit_after = n;
        else if (a == "--screenshot-at" && number(n) && value(s)) o.shots.emplace(n, s);
        else if (a == "--frame-hash" && value(o.frame_hash)) {
        } else if (a == "--audio-out" && value(o.audio_out)) {
        } else if (a == "--input" && value(s)) {
            o.input_scripts.push_back(s);
        } else if (a == "--control") {
            o.control = true;
        } else if (a == "--rtc" && value(s)) {
            ntr::ClockTime t;
            if (!app::parse_clock(s, t)) {
                std::fprintf(stderr, "dwc-native: --rtc wants YYYY-MM-DDTHH:MM:SS, from 2000 to 2099: %s\n", s.c_str());
                return false;
            }
            o.clock = t;
        } else if (a == "--trace-calls") o.trace_calls = true;
        else if (a == "--watch-write" && value(s)) {
            char* end = nullptr;
            const unsigned long w = std::strtoul(s.c_str(), &end, 16);
            if (s.empty() || *end || w == 0 || w > 0xFFFFFFFFul) {
                std::fprintf(stderr, "dwc-native: --watch-write wants a hex address: %s\n", s.c_str());
                return false;
            }
            o.watch_write = uint32_t(w);
        } else if (a == "--ram-dump" && number(n) && value(s)) o.ram_dumps.emplace_back(n, s);
        else if (a == "--perf") o.perf = true;
        else if (!a.empty() && a[0] != '-' && o.rom.empty()) o.rom = a;
        else {
            std::fprintf(stderr, "dwc-native: bad option or value: %s\n", a.c_str());
            return false;
        }
    }
    if (o.rom.empty()) {
        usage(stderr);
        return false;
    }
    if (o.headless) {
        o.unpaced = true;
        if (o.save.empty()) o.no_save = true;
    }
    return true;
}

bool read_file(const std::filesystem::path& p, std::vector<uint8_t>& out) {
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    out.assign(std::istreambuf_iterator<char>(f), {});
    return true;
}

std::filesystem::path program_dir() {
    std::error_code ec;
    const auto exe = std::filesystem::read_symlink("/proc/self/exe", ec);
    return ec ? std::filesystem::path(".") : exe.parent_path();
}

class App final : public ntr::Host {
public:
    // `save`: null to forget what the game saves.
    App(const Options& o, app::Video* video, app::Audio* audio, app::SaveFile* save)
        : opt_(o), video_(video), audio_(audio), save_(save) {}

    bool init(std::string& error) {
        for (const std::string& path : opt_.input_scripts) {
            if (!script_.load(path, error)) return false;
            scripted_ = true;
        }
        if (opt_.control) scripted_ = true;
        if (!opt_.frame_hash.empty()) {
            hash_ = std::fopen(opt_.frame_hash.c_str(), "w");
            if (!hash_) {
                error = "cannot write " + opt_.frame_hash;
                return false;
            }
        }
        if (!opt_.audio_out.empty()) {
            wav_ = std::make_unique<app::WavFile>();
            if (!wav_->open(opt_.audio_out, error)) return false;
        }
        return true;
    }
    ~App() override {
        if (hash_) std::fclose(hash_);
    }
    void attach(ntr::Runtime* rt) { rt_ = rt; }
    uint64_t frames() const { return frame_; }
    bool failed() const { return failed_ || !save_error_.empty(); }
    const std::string& save_error() const { return save_error_; }  // of the last save, if it did not reach the disk

    // Completes the sound file; false if it could not be written.
    bool finish() {
        const bool ok = !wav_ || wav_->close();
        wav_.reset();
        if (!ok) failed_ = true;
        return ok;
    }

    // How much of the ARM9's work the interpreter did (the rest ran recompiled).
    void report() const {
        const uint64_t busy = cycles_ - halted_;
        // Recompiled code charges about one cycle per instruction, so what the interpreter did not take of the busy
        // cycles counts the recompiled instructions.
        const uint64_t native = busy > interp_cycles_ ? busy - interp_cycles_ : 0;
        const auto pct = [](double a, double b) { return b > 0 ? 100.0 * a / b : 0.0; };
        std::printf("dwc-native: ARM9 %.1f%% halted; of its busy cycles %.2f%% in the interpreter (worst frame %.1f%%, "
                    "frame %llu); instructions: %llu interpreted, ~%llu recompiled (%.2f%% interpreted)\n",
                    pct(double(halted_), double(cycles_)), pct(double(interp_cycles_), double(busy)), worst_pct_,
                    (unsigned long long)worst_frame_, (unsigned long long)interp_steps_, (unsigned long long)native,
                    pct(double(interp_steps_), double(interp_steps_ + native)));
        std::printf("dwc-native: sound: %.1f s of 48 kHz stereo, peak %d of 32768\n", double(audio_frames_) / 48000.0,
                    audio_peak_);
    }

    bool on_frame(const ntr::Frame& f) override {
        frame_++;
        interp_steps_ += f.interp_steps;
        cycles_ += f.cycles;
        halted_ += f.halted_cycles;
        interp_cycles_ += f.interp_cycles;
        if (f.cycles > f.halted_cycles) {
            const double p = 100.0 * double(f.interp_cycles) / double(f.cycles - f.halted_cycles);
            if (p > worst_pct_) worst_pct_ = p, worst_frame_ = frame_;
        }

        const auto shots = opt_.shots.equal_range(frame_);
        if (hash_ || shots.first != shots.second) {
            const std::vector<uint8_t> rgb = app::frame_rgb(f);
            if (hash_)
                std::fprintf(hash_, "%llu %016llx %016llx\n", (unsigned long long)frame_,
                             (unsigned long long)app::fnv1a(rgb.data(), rgb.size()), (unsigned long long)f.state_hash);
            for (auto it = shots.first; it != shots.second; ++it) {
                std::string error;
                if (!app::write_png(it->second, rgb, error)) {
                    std::fprintf(stderr, "dwc-native: %s\n", error.c_str());
                    failed_ = true;
                }
            }
        }

        if (video_) {
            SDL_Event e;
            while (SDL_PollEvent(&e)) {
                if (e.type == SDL_EVENT_QUIT || (e.type == SDL_EVENT_KEY_DOWN && e.key.scancode == SDL_SCANCODE_ESCAPE))
                    quit_ = true;
                input_.handle(e, *video_);
            }
            video_->present(f);
        }
        if (!opt_.unpaced) pace();

        if (opt_.control && !control_.step(frame_, f, rt_->main_ram(), script_)) quit_ = true;

        // What the DS reads during the next frame.
        const app::DsInput in = scripted_ ? script_.at(frame_ + 1) : input_.state();
        const uint32_t pressed = scripted_ ? in.keys & ~last_keys_ : input_.take_pressed();
        last_keys_ = in.keys;
        rt_->set_buttons(in.keys, pressed);
        if (in.touching) rt_->touch(in.x, in.y);
        else rt_->release_touch();

        if (opt_.exit_after && frame_ >= opt_.exit_after) return false;
        return !quit_;
    }

    void on_audio(const int16_t* samples, size_t frames) override {
        audio_frames_ += frames;
        for (size_t i = 0; i < frames * 2; i++) audio_peak_ = std::max(audio_peak_, std::abs(int(samples[i])));
        if (audio_) audio_->push(samples, frames);
        if (wav_) wav_->push(samples, frames);
    }

    void on_save(const uint8_t* data, size_t size) override {
        if (!save_) return;
        // The game cannot tell, so say it where the player looks; a later write holds everything this one did.
        const bool was_failing = !save_error_.empty();
        std::string error;
        save_error_ = save_->write(data, size, error) ? "" : error;
        if (save_error_.empty() == !was_failing) return;
        if (video_) video_->set_note(save_error_.empty() ? "" : "SAVE FAILED");
        if (save_error_.empty()) std::fprintf(stderr, "dwc-native: the save is written again\n");
        else std::fprintf(stderr, "dwc-native: %s\n", save_error_.c_str());
    }

private:
    void pace() {
        using clock = std::chrono::steady_clock;
        const auto now = clock::now();
        const auto frame = std::chrono::duration_cast<clock::duration>(std::chrono::duration<double>(kFrameSeconds));
        if (next_ == clock::time_point{} || now - next_ > std::chrono::milliseconds(100)) next_ = now;  // start, or fell behind
        next_ += frame;
        if (next_ > now) SDL_DelayPrecise(uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(next_ - now).count()));
    }

    const Options& opt_;
    app::Video* video_;
    app::Audio* audio_;
    app::SaveFile* save_;
    ntr::Runtime* rt_ = nullptr;
    app::Input input_;
    app::InputScript script_;
    app::Control control_;
    bool scripted_ = false;
    uint32_t last_keys_ = 0;
    FILE* hash_ = nullptr;
    std::unique_ptr<app::WavFile> wav_;
    uint64_t frame_ = 0, interp_steps_ = 0, cycles_ = 0, halted_ = 0, interp_cycles_ = 0, worst_frame_ = 0;
    double worst_pct_ = 0;
    uint64_t audio_frames_ = 0;
    int audio_peak_ = 0;
    bool quit_ = false, failed_ = false;
    std::string save_error_;
    std::chrono::steady_clock::time_point next_{};
};

}  // namespace

int main(int argc, char** argv) {
    Options opt;
    if (!parse(argc, argv, opt)) return 2;

    std::vector<uint8_t> rom_bytes;
    if (!read_file(opt.rom, rom_bytes)) {
        std::fprintf(stderr, "dwc-native: cannot read %s\n", opt.rom.c_str());
        return 1;
    }
    try {
        const ydie::RomCheck check = ydie::check_rom(ntr::Rom::from_bytes(rom_bytes));
        if (!check.ok()) {
            std::fprintf(stderr, "dwc-native: %s: %s\n", opt.rom.c_str(), check.message.c_str());
            return 1;
        }
        if (check.match == ydie::RomMatch::SameCode) std::printf("dwc-native: %s\n", check.message.c_str());
    } catch (const ntr::RomError& e) {
        std::fprintf(stderr, "dwc-native: %s: not a DS ROM (%s)\n", opt.rom.c_str(), e.what());
        return 1;
    }

    const std::filesystem::path module_path =
        opt.game_module.empty() ? program_dir() / "libydie_game.so" : std::filesystem::path(opt.game_module);
    ydie::GameModule module;
    std::string error;
    if (!module.load(module_path, error)) {
        std::fprintf(stderr, "dwc-native: %s\n(the game module is built from your ROM: configure with -DYDIE_ROM=<rom.nds>"
                             " or put it at rom/YDIE.nds, then build)\n",
                     error.c_str());
        return 1;
    }

    ntr::RuntimeOptions ro;
    ro.cpu_speed = opt.cpu_speed;
    ro.fast_cart = opt.fast_cart;
    ro.trace_calls = opt.trace_calls;
    ro.perf = opt.perf;
    // The game's online servers closed in 2014. Letting it look for them freezes the window while a name server does
    // not answer (melonDS waits for it), and gives a DS game the run of this computer's network, for nothing.
    ro.internet = false;
    ro.watch_write = opt.watch_write;
    ro.ram_dumps = opt.ram_dumps;
    ro.frame_hash = !opt.frame_hash.empty();
    if (opt.save.empty()) opt.save = std::filesystem::path(opt.rom).replace_extension(".sav").string();
    app::SaveFile save;
    if (!opt.no_save) {
        if (!save.open(opt.save, error)) {
            std::fprintf(stderr, "dwc-native: %s\n(--save FILE uses another one, --no-save plays without saving)\n", error.c_str());
            return 1;
        }
        if (!save.known())
            std::fprintf(stderr, "dwc-native: %s is not a save of this game: the game starts a new one, and this file is kept "
                                 "beside it as .bak when it saves\n",
                         save.path().c_str());
        else if (!save.data().empty())
            std::printf("dwc-native: save %s (%zu bytes)\n", save.path().c_str(), save.data().size());
        ro.save_data = save.data();
    }

    std::unique_ptr<app::Video> video;
    std::unique_ptr<app::Audio> audio;
    if (!opt.headless) {
        if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO)) {
            std::fprintf(stderr, "dwc-native: SDL: %s\n", SDL_GetError());
            return 1;
        }
        video = std::make_unique<app::Video>();
        if (!video->open(opt.scale, error)) {
            std::fprintf(stderr, "dwc-native: %s\n", error.c_str());
            return 1;
        }
        audio = std::make_unique<app::Audio>();
        if (!audio->open(error)) {
            std::fprintf(stderr, "dwc-native: %s (continuing without sound)\n", error.c_str());
            audio.reset();
        }
    }

    App host(opt, video.get(), audio.get(), opt.no_save ? nullptr : &save);
    if (!host.init(error)) {
        std::fprintf(stderr, "dwc-native: %s\n", error.c_str());
        return 1;
    }
    const auto t0 = std::chrono::steady_clock::now();
    int status = 0;
    {
        // The game seeds its random draws with the time of day and looks for the owner's birthday in the date.
        const bool test = opt.headless || opt.control || !opt.input_scripts.empty();
        ro.clock = opt.clock.value_or(test ? ntr::ClockTime{} : app::local_clock(std::time(nullptr)));
        std::printf("dwc-native: DS clock %s\n", app::clock_text(ro.clock).c_str());
        auto rt = ntr::Runtime::create(std::move(rom_bytes), module.code(), host, std::move(ro));
        host.attach(rt.get());
        status = rt->run();
    }
    const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::printf("dwc-native: %llu frames in %.1f s (%.0f frames/s)\n", (unsigned long long)host.frames(), secs,
                secs > 0 ? double(host.frames()) / secs : 0.0);
    host.report();
    if (!host.finish()) std::fprintf(stderr, "dwc-native: cannot write %s\n", opt.audio_out.c_str());
    if (!host.save_error().empty())
        std::fprintf(stderr, "dwc-native: THE LAST SAVE WAS LOST: %s\n", host.save_error().c_str());
    if (status == 0 && host.failed()) status = 1;
    video.reset();
    audio.reset();
    if (!opt.headless) SDL_Quit();
    return status;
}
