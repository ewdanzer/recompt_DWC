// ControlProcess: dwc-native --headless --control as a child process, its standard input and output one socket
// (src/app/control.hpp). Shared by OracleClient (the farm read in the background) and OracleSession (one command at a
// time). Development builds only.
#pragma once
#include <sys/types.h>

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "farm_snapshot.hpp"

namespace remake::oracle {

struct OracleConfig {
    std::filesystem::path dwc_native, rom, save, input_script;
    int speed = 1;                       // game frames per tick (60 ticks a second), 1 to 16 (OracleClient only)
    uint32_t fast_forward_to_scene = 3;  // run at full speed until this scene (3 = the base), then at `speed`
    uint32_t fast_forward_limit = 6000;  // ...or until this frame
};

class ControlProcess {
public:
    ControlProcess() = default;
    ControlProcess(const ControlProcess&) = delete;
    ControlProcess& operator=(const ControlProcess&) = delete;
    ~ControlProcess();

    // Starts dwc-native <rom> --headless --control --save <a temporary copy of save> [--input <script>].
    bool start(const OracleConfig& config, std::string& error);
    // The answer without its "> ". Empty optional: dwc-native answered "error: ..." (it is still there), or it is gone
    // or silent for 10 s (then alive() turns false).
    std::optional<std::string> ask(const std::string& command);
    bool alive() const { return alive_; }
    bool silent() const { return silent_; }  // stopped answering, rather than closing the connection
    pid_t pid() const { return pid_; }
    void close_input();       // the end of dwc-native's input: it ends the game (safe from another thread)
    std::string end_reason(); // after it is gone: how it ended and the last line of its log; reaps it
    void stop();              // ends the game, waits for it (kills it after 2 s), removes the temporary folder

private:
    std::optional<std::string> gone();
    std::filesystem::path work_;  // temporary folder: the save's copy, dwc-native's log
    pid_t pid_ = -1;
    bool reaped_ = true;
    int fd_ = -1;
    bool alive_ = false, silent_ = false;
    std::string buffer_;
};

// Main RAM through the protocol's `read`.
class ProtocolReader : public RamReader {
public:
    explicit ProtocolReader(ControlProcess& process) : process_(process) {}
    std::vector<uint8_t> read(uint32_t address, uint32_t size) override;

private:
    ControlProcess& process_;
};

}  // namespace remake::oracle
