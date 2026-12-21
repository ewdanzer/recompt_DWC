#include "control.hpp"

#include <cstdio>
#include <cstring>
#include <iostream>
#include <sstream>
#include <string>

#include "video.hpp"

namespace app {
namespace {

constexpr uint32_t kRam = 0x02000000;

void answer(const std::string& text) {
    std::printf("> %s\n", text.c_str());
    std::fflush(stdout);
}

bool in_ram(uint32_t address, uint64_t bytes, size_t ram) {
    return address >= kRam && bytes > 0 && uint64_t(address - kRam) + bytes <= ram;
}

std::string hex(std::span<const uint8_t> bytes) {
    static const char* digits = "0123456789abcdef";
    std::string s;
    s.reserve(bytes.size() * 2);
    for (uint8_t b : bytes) s += {digits[b >> 4], digits[b & 15]};
    return s;
}

}  // namespace

bool Control::step(uint64_t frame, const ntr::Frame& picture, std::span<uint8_t> ram, InputScript& script) {
    if (frame < resume_at_) return true;
    if (resume_at_) answer("frame " + std::to_string(frame));
    std::string line, error;
    while (std::getline(std::cin, line)) {
        std::istringstream in(line);
        std::string word;
        if (!(in >> word)) continue;
        uint32_t address = 0, value = 0;
        long long count = 0;
        if (word == "run") {
            if (!(in >> count) || count <= 0) {
                answer("error: run wants a number of frames");
                continue;
            }
            resume_at_ = frame + uint64_t(count);
            return true;
        }
        if (word == "read") {
            if (in >> std::hex >> address >> std::dec >> count && count > 0 && in_ram(address, uint64_t(count), ram.size()))
                answer(hex(ram.subspan(address - kRam, size_t(count))));
            else answer("error: read wants a main RAM address (hex) and a number of bytes");
        } else if (word == "write") {
            if (in >> std::hex >> address >> value && in_ram(address, 4, ram.size())) {
                std::memcpy(&ram[address - kRam], &value, 4);
                answer("ok");
            } else answer("error: write wants a main RAM address and a word (both hex)");
        } else if (word == "shot") {
            std::string path;
            std::getline(in >> std::ws, path);
            answer(write_png(path, frame_rgb(picture), error) ? "ok" : "error: " + error);
        } else if (word.find_first_not_of("0123456789") == std::string::npos) {
            if (std::stoull(word.substr(0, 18)) <= frame) answer("error: frame " + word + " is over");
            else answer(script.add(line, error) ? "ok" : "error: " + error);
        } else {
            answer("error: unknown command " + word);
        }
    }
    return false;
}

}  // namespace app
