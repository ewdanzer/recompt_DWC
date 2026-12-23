#include "oracle_client.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>

namespace remake::oracle {

namespace {

using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

constexpr auto kTick = std::chrono::microseconds(16667);  // 60 ticks a second
constexpr int kFastForwardChunk = 60;

}  // namespace

OracleClient::~OracleClient() {
    stop();
}

bool OracleClient::start(const OracleConfig& config, std::string& error) {
    if (thread_.joinable()) stop();  // a previous game, ended or not
    if (!process_.start(config, error)) return false;
    config_ = config;
    stopping_ = false;
    set_speed(config.speed);
    {
        std::lock_guard lock(mutex_);
        latest_.reset();
        error_.clear();
    }
    running_ = true;
    thread_ = std::thread(&OracleClient::loop, this);
    return true;
}

void OracleClient::loop() {
    bool fast = config_.fast_forward_limit > 0;
    auto next = Clock::now();
    while (!stopping_) {
        const int frames = fast ? kFastForwardChunk : speed_.load();
        const std::optional<std::string> ran = process_.ask("run " + std::to_string(frames));
        unsigned long long frame = 0;
        if (!ran || std::sscanf(ran->c_str(), "frame %llu", &frame) != 1) {
            if (!stopping_) stopped(process_.silent() ? "dwc-native stopped answering" : "dwc-native stopped");
            return;
        }
        ProtocolReader reader(process_);
        FarmSnapshot snapshot = read_farm(reader, frame);
        if (!process_.alive()) {
            if (!stopping_) stopped(process_.silent() ? "dwc-native stopped answering" : "dwc-native stopped");
            return;
        }
        {
            std::lock_guard lock(mutex_);
            latest_ = snapshot;
        }
        if (fast && (snapshot.scene == config_.fast_forward_to_scene || frame >= config_.fast_forward_limit)) {
            fast = false;
            next = Clock::now();
        }
        if (!fast) {
            next += kTick;
            const auto now = Clock::now();
            if (next < now - 250ms) next = now;  // fell behind: do not try to catch up
            std::this_thread::sleep_until(next);
        }
    }
}

void OracleClient::stopped(const std::string& why) {
    std::string message = why;
    if (const std::string reason = process_.end_reason(); !reason.empty()) {
        // "killed by signal 9 (last log line)" reads as "<why>: killed by signal 9 (last log line)"
        message += (reason[0] == '(' ? " " : ": ") + reason;
    }
    {
        std::lock_guard lock(mutex_);
        error_ = message;
    }
    running_ = false;
}

std::optional<FarmSnapshot> OracleClient::latest() const {
    std::lock_guard lock(mutex_);
    return latest_;
}

void OracleClient::set_speed(int frames_per_tick) {
    speed_ = std::clamp(frames_per_tick, 1, 16);
}

bool OracleClient::running() const {
    return running_;
}

std::string OracleClient::error() const {
    std::lock_guard lock(mutex_);
    return error_;
}

pid_t OracleClient::pid() const {
    return process_.pid();
}

void OracleClient::stop() {
    stopping_ = true;
    process_.close_input();  // the end of dwc-native's input: it ends the game
    if (thread_.joinable()) thread_.join();
    process_.stop();
    running_ = false;
}

}  // namespace remake::oracle
