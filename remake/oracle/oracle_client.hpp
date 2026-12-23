// OracleClient: runs the recompiled game (dwc-native --headless --control) as a separate process and keeps the farm's
// latest state, read in a background thread (docs/plano-remake-hd2d.md, M1). The protocol: src/app/control.hpp.
// Development builds only: the published remake never contains the recompiled game.
#pragma once

#include <sys/types.h>

#include <atomic>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

#include "control_process.hpp"
#include "farm_snapshot.hpp"

namespace remake::oracle {

class OracleClient {
public:
    OracleClient() = default;
    OracleClient(const OracleClient&) = delete;
    OracleClient& operator=(const OracleClient&) = delete;
    ~OracleClient();

    // Starts dwc-native <rom> --headless --control --save <a temporary copy of save> --input <script>.
    bool start(const OracleConfig& config, std::string& error);
    std::optional<FarmSnapshot> latest() const;  // the last complete state read; safe from any thread
    void set_speed(int frames_per_tick);         // clamped to 1..16
    bool running() const;
    std::string error() const;                   // why it stopped, if it did
    pid_t pid() const;
    void stop();                                 // ends the game (end of its input), waits for it; idempotent

private:
    void loop();
    void stopped(const std::string& why);

    OracleConfig config_;
    ControlProcess process_;
    std::thread thread_;
    std::atomic<bool> running_{false}, stopping_{false};
    std::atomic<int> speed_{1};
    mutable std::mutex mutex_;
    std::optional<FarmSnapshot> latest_;
    std::string error_;
};

}  // namespace remake::oracle
