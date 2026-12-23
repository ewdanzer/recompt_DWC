#include "oracle_session.hpp"

#include <cstdio>
#include <cstring>

namespace remake::oracle {

namespace {
constexpr uint32_t kSceneAddress = 0x0210CEB0;  // docs/rom-facts.md, "Cenas e overlays"
constexpr uint32_t kSceneChunk = 25;
}  // namespace

bool OracleSession::start(const OracleConfig& config, std::string& error) {
    frame_ = 0;
    error_.clear();
    return process_.start(config, error);
}

uint64_t OracleSession::run(uint32_t frames) {
    const std::optional<std::string> ran = process_.ask("run " + std::to_string(frames));
    unsigned long long frame = 0;
    if (!ran || std::sscanf(ran->c_str(), "frame %llu", &frame) != 1) {
        if (error_.empty()) error_ = process_.alive() ? "run refused" : "dwc-native stopped";
        return 0;
    }
    frame_ = frame;
    return frame_;
}

std::vector<uint8_t> OracleSession::read(uint32_t address, uint32_t size) {
    ProtocolReader reader(process_);
    return reader.read(address, size);
}

bool OracleSession::write(uint32_t address, uint32_t word) {
    char command[48];
    std::snprintf(command, sizeof command, "write %08x %08x", address, word);
    return process_.ask(command).has_value();
}

bool OracleSession::touch(int x, int y, int hold_frames) {
    char command[64];
    std::snprintf(command, sizeof command, "%llu %d TOUCH %d %d", (unsigned long long)(frame_ + 1), hold_frames, x, y);
    return process_.ask(command).has_value();
}

uint64_t OracleSession::run_until_scene(uint32_t scene, uint64_t limit) {
    for (;;) {
        const std::vector<uint8_t> b = read(kSceneAddress, 4);
        if (b.size() == 4) {
            uint32_t now;
            std::memcpy(&now, b.data(), 4);
            if (now == scene && frame_ > 0) return frame_;
        }
        if (frame_ >= limit || run(kSceneChunk) == 0) return 0;
    }
}

uint64_t OracleSession::run_until_base(uint64_t limit) {
    for (;;) {
        if (run_until_scene(3, limit) == 0) return 0;
        const FarmSnapshot farm = read_farm(*this, frame_);
        if (farm.scene == 3 && !farm.digimon.empty()) return frame_;
        if (frame_ >= limit || run(kSceneChunk) == 0) return 0;
    }
}

void OracleSession::stop() {
    process_.stop();
}

}  // namespace remake::oracle
