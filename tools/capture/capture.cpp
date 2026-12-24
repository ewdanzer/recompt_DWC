// ydie-capture: runs the game in the melonDS core with no window, frame-exact.
//
//   ydie-capture --rom rom/YDIE.nds --frames 1800
//                [--shot 300:golden/f0300.png ...]   both screens stacked, 256x384 RGB
//                [--hash-log golden/hashes.txt]      one "frame hash" line per frame
//                [--input script.txt ...]            scripted keys and touch (format below; repeatable)
//                [--slot-dir golden/dumps]           dumps of the overlay slot (see below)
//                [--slot-settle 60] [--slot-size 0x80200]
//                [--ram-dump A[-B]:dir]             main RAM (4 MiB) after frames A..B, one dir/fNNNNNN.bin each
//                [--audio-out golden/audio.wav]      the sound, 48 kHz 16-bit stereo
//                [--save in.sav] [--save-out out.sav]   the cartridge's save: loaded at power-on (never written
//                                                    to), written after the last frame
//                [--rtc 2010-01-01T12:00:00] [--verbose]
//                [--gdb-port N]                      melonDS's GDB stub: ARM9 on N, ARM7 on N+1; the ARM9 waits
//                                                    for gdb before the first instruction
//
// Frame N is the state after the N-th RunFrame(); input listed for frame N is held
// during that RunFrame(). Input script, one event per line ('#' starts a comment):
//   <frame> <hold> KEY [KEY...]      keys: A B SELECT START RIGHT LEFT UP DOWN R L X Y
//   <frame> <hold> TOUCH <x> <y>     bottom-screen coordinates, 0..255 / 0..191
//   <frame> <hold> DRAG <x0> <y0> <x1> <y1>   stylus moves in a straight line from (x0, y0) on frame N
//                                             to (x1, y1) on the last held frame (hold >= 2)
// Several --input files add up. The format and the DRAG steps match dwc-native (src/app/input.cpp).
//
// Overlay slot: every frame the first 0x100 bytes at arm9:0x02112D80 are hashed; when
// they change, a dump of --slot-size bytes is written --slot-settle frames after the
// last change (enough for the asynchronous card read and FS_StartOverlay to finish),
// plus one at the last frame. tools/ovl_check.py matches the dumps against the ROM.
//
// Fixed BIOS (FreeBIOS + direct boot), generated firmware, fixed RTC and no JIT, so two
// runs with the same input give the same frame hashes.
#include "Args.h"
#include "GPU.h"
#include "NDS.h"
#include "NDSCart.h"
#include "Platform.h"
#include "SPI_Firmware.h"

#include <png.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

namespace melonDS::Platform { extern int g_log_level; }

using namespace melonDS;

namespace
{

constexpr u32 kSlotBase = 0x02112D80;
constexpr u32 kProbeSize = 0x100;
constexpr int kWidth = 256;
constexpr int kHeight = 192;

struct InputEvent
{
    u32 frame = 0;
    u32 hold = 1;
    u32 keys = 0; // bit set = pressed, melonDS key order
    bool touch = false;
    u16 x = 0, y = 0;
    bool drag = false;
    u16 x1 = 0, y1 = 0; // DRAG: where the stylus ends
};

struct Options
{
    std::string rom;
    u32 frames = 600;
    std::vector<std::pair<u32, std::string>> shots;
    std::string hash_log;
    std::vector<std::string> inputs;
    std::string slot_dir;
    u32 slot_settle = 60;
    u32 slot_size = 0x80200;
    u32 ram_from = 0, ram_to = 0; // --ram-dump frames, inclusive; 0 = none
    std::string ram_dir;
    std::string save, save_out, audio_out;
    int rtc[6] = {2010, 1, 1, 12, 0, 0};
    bool verbose = false;
    u32 gdb_port = 0;  // 0: no stub
};

[[noreturn]] void Fail(const std::string& msg)
{
    std::fprintf(stderr, "ydie-capture: %s\n", msg.c_str());
    std::exit(1);
}

// 48 kHz 16-bit stereo PCM.
bool WriteWavHeader(FILE* f, u32 bytes)
{
    const u32 h[11] = {0x46464952, 36 + bytes, 0x45564157, 0x20746D66, 16, 0x00020001,
                       48000, 48000 * 4, 0x00100004, 0x61746164, bytes};
    return std::fwrite(h, sizeof h, 1, f) == 1;
}

u32 KeyBit(const std::string& name)
{
    static const char* const kNames[] = {"A", "B", "SELECT", "START", "RIGHT", "LEFT",
                                         "UP", "DOWN", "R", "L", "X", "Y"};
    for (u32 i = 0; i < 12; i++)
        if (name == kNames[i])
            return 1u << i;
    Fail("unknown key '" + name + "'");
}

std::vector<InputEvent> LoadInput(const std::string& path)
{
    std::ifstream in(path);
    if (!in)
        Fail("cannot open input script " + path);
    std::vector<InputEvent> events;
    std::string line;
    int lineno = 0;
    while (std::getline(in, line))
    {
        lineno++;
        line = line.substr(0, line.find('#'));
        std::istringstream ss(line);
        InputEvent ev;
        if (!(ss >> ev.frame))
            continue;
        if (!(ss >> ev.hold) || ev.hold == 0)
            Fail(path + ":" + std::to_string(lineno) + ": expected '<frame> <hold> ...'");
        std::string word;
        while (ss >> word)
        {
            if (word == "DRAG")
            {
                if (!(ss >> ev.x >> ev.y >> ev.x1 >> ev.y1) || ev.hold < 2 || ev.x >= kWidth || ev.x1 >= kWidth ||
                    ev.y >= kHeight || ev.y1 >= kHeight)
                    Fail(path + ":" + std::to_string(lineno) + ": DRAG needs a hold of 2 or more and x0 y0 x1 y1");
                ev.touch = ev.drag = true;
            }
            else if (word == "TOUCH")
            {
                if (!(ss >> ev.x >> ev.y) || ev.x >= kWidth || ev.y >= kHeight)
                    Fail(path + ":" + std::to_string(lineno) + ": TOUCH needs x (0-255) and y (0-191)");
                ev.touch = true;
            }
            else
                ev.keys |= KeyBit(word);
        }
        events.push_back(ev);
    }
    return events;
}

u64 Fnv1a(const u8* p, size_t n, u64 h = 0xcbf29ce484222325ULL)
{
    for (size_t i = 0; i < n; i++)
    {
        h ^= p[i];
        h *= 0x100000001b3ULL;
    }
    return h;
}

// Framebuffer pixels are 0xAARRGGBB words; output is packed RGB, top screen first.
std::vector<u8> ToRgb(const u32* top, const u32* bottom)
{
    std::vector<u8> rgb(kWidth * kHeight * 2 * 3);
    size_t o = 0;
    for (const u32* screen : {top, bottom})
        for (int i = 0; i < kWidth * kHeight; i++)
        {
            u32 p = screen[i];
            rgb[o++] = (p >> 16) & 0xFF;
            rgb[o++] = (p >> 8) & 0xFF;
            rgb[o++] = p & 0xFF;
        }
    return rgb;
}

void WritePng(const std::string& path, const std::vector<u8>& rgb)
{
    std::filesystem::path p(path);
    if (p.has_parent_path())
        std::filesystem::create_directories(p.parent_path());
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f)
        Fail("cannot write " + path);
    png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, nullptr, nullptr, nullptr);
    png_infop info = png_create_info_struct(png);
    if (!png || !info || setjmp(png_jmpbuf(png)))
        Fail("libpng error writing " + path);
    png_init_io(png, f);
    png_set_IHDR(png, info, kWidth, kHeight * 2, 8, PNG_COLOR_TYPE_RGB, PNG_INTERLACE_NONE,
                 PNG_COMPRESSION_TYPE_DEFAULT, PNG_FILTER_TYPE_DEFAULT);
    png_write_info(png, info);
    for (int y = 0; y < kHeight * 2; y++)
        png_write_row(png, const_cast<u8*>(&rgb[y * kWidth * 3]));
    png_write_end(png, nullptr);
    png_destroy_write_struct(&png, &info);
    std::fclose(f);
}

std::unique_ptr<u8[]> ReadFile(const std::string& path, u32& len)
{
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    if (!in)
        Fail("cannot open " + path);
    len = static_cast<u32>(in.tellg());
    auto data = std::make_unique<u8[]>(len);
    in.seekg(0);
    in.read(reinterpret_cast<char*>(data.get()), len);
    return data;
}

u32 ParseU32(const std::string& s)
{
    try { return static_cast<u32>(std::stoul(s, nullptr, 0)); }
    catch (...) { Fail("bad number '" + s + "'"); }
}

Options ParseArgs(int argc, char** argv)
{
    Options o;
    for (int i = 1; i < argc; i++)
    {
        std::string a = argv[i];
        auto next = [&]() -> std::string {
            if (i + 1 >= argc)
                Fail(a + " needs a value");
            return argv[++i];
        };
        if (a == "--rom") o.rom = next();
        else if (a == "--frames") o.frames = ParseU32(next());
        else if (a == "--shot")
        {
            std::string v = next();
            size_t colon = v.find(':');
            if (colon == std::string::npos)
                Fail("--shot expects <frame>:<file.png>");
            o.shots.emplace_back(ParseU32(v.substr(0, colon)), v.substr(colon + 1));
        }
        else if (a == "--hash-log") o.hash_log = next();
        else if (a == "--input") o.inputs.push_back(next());
        else if (a == "--slot-dir") o.slot_dir = next();
        else if (a == "--ram-dump")
        {
            std::string v = next();
            size_t colon = v.find(':'), dash = v.find('-');
            if (colon == std::string::npos || colon + 1 == v.size())
                Fail("--ram-dump expects <frame>[-<frame>]:<dir>");
            o.ram_from = ParseU32(v.substr(0, std::min(colon, dash)));
            o.ram_to = dash < colon ? ParseU32(v.substr(dash + 1, colon - dash - 1)) : o.ram_from;
            o.ram_dir = v.substr(colon + 1);
            if (o.ram_from == 0 || o.ram_to < o.ram_from)
                Fail("--ram-dump frames must be 1 <= A <= B");
        }
        else if (a == "--save") o.save = next();
        else if (a == "--save-out") o.save_out = next();
        else if (a == "--audio-out") o.audio_out = next();
        else if (a == "--slot-settle") o.slot_settle = ParseU32(next());
        else if (a == "--slot-size") o.slot_size = ParseU32(next());
        else if (a == "--rtc")
        {
            std::string v = next();
            if (std::sscanf(v.c_str(), "%d-%d-%dT%d:%d:%d", &o.rtc[0], &o.rtc[1], &o.rtc[2],
                            &o.rtc[3], &o.rtc[4], &o.rtc[5]) != 6)
                Fail("--rtc expects YYYY-MM-DDTHH:MM:SS");
        }
        else if (a == "--verbose") o.verbose = true;
        else if (a == "--gdb-port")
        {
            o.gdb_port = ParseU32(next());
            if (o.gdb_port == 0 || o.gdb_port > 65534)
                Fail("--gdb-port expects 1..65534");
        }
        else Fail("unknown option " + a);
    }
    if (o.rom.empty())
        Fail("--rom is required");
    return o;
}

} // namespace

int main(int argc, char** argv)
{
    Options opt = ParseArgs(argc, argv);
    Platform::g_log_level = opt.verbose ? Platform::Debug : Platform::Warn;
    std::vector<InputEvent> events;
    for (const std::string& path : opt.inputs)
    {
        std::vector<InputEvent> more = LoadInput(path);
        events.insert(events.end(), more.begin(), more.end());
    }

    u32 romlen = 0;
    auto rom = ReadFile(opt.rom, romlen);
    NDSCart::NDSCartArgs cart_args;
    if (!opt.save.empty())
        cart_args.SRAM = ReadFile(opt.save, cart_args.SRAMLength);
    auto cart = NDSCart::ParseROM(std::move(rom), romlen, nullptr, std::move(cart_args));
    if (!cart)
        Fail("melonDS could not parse " + opt.rom);

    NDSArgs args;           // FreeBIOS, generated DS firmware, software renderer
    args.JIT = std::nullopt;
    if (opt.gdb_port)
        args.GDB = GDBArgs{u16(opt.gdb_port + 1), u16(opt.gdb_port), false, true};
    auto nds = std::make_unique<NDS>(std::move(args), nullptr);
    nds->SetNDSCart(std::move(cart));
    nds->Reset();
    nds->RTC.SetDateTime(opt.rtc[0], opt.rtc[1], opt.rtc[2], opt.rtc[3], opt.rtc[4], opt.rtc[5]);
    if (nds->NeedsDirectBoot())
        nds->SetupDirectBoot(std::filesystem::path(opt.rom).filename().string());
    nds->Start();

    FILE* hashlog = nullptr;
    if (!opt.hash_log.empty())
    {
        std::filesystem::path p(opt.hash_log);
        if (p.has_parent_path())
            std::filesystem::create_directories(p.parent_path());
        hashlog = std::fopen(opt.hash_log.c_str(), "w");
        if (!hashlog)
            Fail("cannot write " + opt.hash_log);
    }
    if (!opt.slot_dir.empty())
        std::filesystem::create_directories(opt.slot_dir);

    const u8* slot = nds->MainRAM + (kSlotBase & nds->MainRAMMask);
    if ((kSlotBase & nds->MainRAMMask) + opt.slot_size > nds->MainRAMMask + 1)
        Fail("--slot-size goes past the end of main RAM");
    u64 last_probe = Fnv1a(slot, kProbeSize);
    u32 dump_at = 0;
    auto dump_slot = [&](u32 frame) {
        char name[64];
        std::snprintf(name, sizeof name, "slot_f%06u.bin", frame);
        std::string path = (std::filesystem::path(opt.slot_dir) / name).string();
        FILE* f = std::fopen(path.c_str(), "wb");
        if (!f || std::fwrite(slot, 1, opt.slot_size, f) != opt.slot_size)
            Fail("cannot write " + path);
        std::fclose(f);
        std::printf("frame %u: slot dump %s\n", frame, name);
    };

    FILE* wav = nullptr;
    u32 wav_bytes = 0;
    std::vector<s16> sound;
    if (!opt.audio_out.empty())
    {
        wav = std::fopen(opt.audio_out.c_str(), "wb");
        if (!wav || !WriteWavHeader(wav, 0))
            Fail("cannot write " + opt.audio_out);
    }

    auto t0 = std::chrono::steady_clock::now();
    for (u32 frame = 1; frame <= opt.frames; frame++)
    {
        u32 pressed = 0;
        const InputEvent* touch = nullptr;
        for (const InputEvent& ev : events)
            if (frame >= ev.frame && frame < ev.frame + ev.hold)
            {
                pressed |= ev.keys;
                if (ev.touch)
                    touch = &ev;
            }
        nds->SetKeyMask(~pressed & 0xFFF);
        if (touch && touch->drag)
        {
            const int t = int(frame - touch->frame), n = int(touch->hold - 1);
            nds->TouchScreen(u16(touch->x + (int(touch->x1) - int(touch->x)) * t / n),
                             u16(touch->y + (int(touch->y1) - int(touch->y)) * t / n));
        }
        else if (touch)
            nds->TouchScreen(touch->x, touch->y);
        else
            nds->ReleaseScreen();

        nds->RunFrame();

        if (wav)
        {
            sound.resize(size_t(nds->SPU.GetOutputSize()) * 2);
            const int got = nds->SPU.ReadOutput(sound.data(), int(sound.size() / 2));
            if (std::fwrite(sound.data(), 4, size_t(got), wav) != size_t(got))
                Fail("cannot write " + opt.audio_out);
            wav_bytes += u32(got) * 4;
        }

        void* top = nullptr;
        void* bottom = nullptr;
        if (!nds->GPU.GetFramebuffers(&top, &bottom))
            Fail("renderer has no RAM framebuffers");
        std::vector<u8> rgb = ToRgb(static_cast<const u32*>(top), static_cast<const u32*>(bottom));
        if (hashlog)
            std::fprintf(hashlog, "%u %016llx\n", frame, static_cast<unsigned long long>(Fnv1a(rgb.data(), rgb.size())));
        for (const auto& [shot_frame, path] : opt.shots)
            if (shot_frame == frame)
            {
                WritePng(path, rgb);
                std::printf("frame %u: screenshot %s\n", frame, path.c_str());
            }

        if (frame >= opt.ram_from && frame <= opt.ram_to && opt.ram_from)
        {
            std::filesystem::create_directories(opt.ram_dir);
            char name[32];
            std::snprintf(name, sizeof name, "f%06u.bin", frame);
            std::string path = (std::filesystem::path(opt.ram_dir) / name).string();
            FILE* f = std::fopen(path.c_str(), "wb");
            if (!f || std::fwrite(nds->MainRAM, 1, nds->MainRAMMask + 1, f) != nds->MainRAMMask + 1)
                Fail("cannot write " + path);
            std::fclose(f);
        }

        if (!opt.slot_dir.empty())
        {
            u64 probe = Fnv1a(slot, kProbeSize);
            if (probe != last_probe)
            {
                std::printf("frame %u: slot probe changed (%016llx)\n", frame, static_cast<unsigned long long>(probe));
                last_probe = probe;
                dump_at = frame + opt.slot_settle;
            }
            if (frame == dump_at || frame == opt.frames)
                dump_slot(frame);
        }
    }
    double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::printf("ran %u frames in %.1f s (%.0f fps)\n", opt.frames, secs, opt.frames / secs);
    if (hashlog)
        std::fclose(hashlog);
    if (wav && (std::fseek(wav, 0, SEEK_SET) != 0 || !WriteWavHeader(wav, wav_bytes) || std::fclose(wav) != 0))
        Fail("cannot write " + opt.audio_out);
    if (!opt.save_out.empty())
    {
        const u32 len = nds->NDSCartSlot.GetSaveMemoryLength();
        FILE* f = std::fopen(opt.save_out.c_str(), "wb");
        if (!f || std::fwrite(nds->NDSCartSlot.GetSaveMemory(), 1, len, f) != len || std::fclose(f) != 0)
            Fail("cannot write " + opt.save_out);
    }
    return 0;
}
