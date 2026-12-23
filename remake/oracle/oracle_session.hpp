// OracleSession: the recompiled game driven one command at a time, for the tests that compare the remake's core with
// the original (docs/plano-remake-cuidado.md): write a state, run some frames, read it back. Development builds only.
#pragma once
#include <sys/types.h>

#include <cstdint>
#include <string>
#include <vector>

#include "control_process.hpp"
#include "farm_snapshot.hpp"

namespace remake::oracle {

class OracleSession : public RamReader {
public:
    bool start(const OracleConfig& config, std::string& error);  // speed and fast-forward are ignored
    uint64_t run(uint32_t frames);  // the frame reached; 0 if the game is gone (see error())
    std::vector<uint8_t> read(uint32_t address, uint32_t size) override;  // empty if it cannot be read
    bool write(uint32_t address, uint32_t word);
    bool touch(int x, int y, int hold_frames = 6);  // the bottom screen, from the next frame
    // Runs in 25-frame chunks until the scene (0x0210CEB0) is `scene`: the frame then, or 0 if `limit` came first.
    uint64_t run_until_scene(uint32_t scene, uint64_t limit);
    // The base, ready to play: scene 3 and the first Digimon's record in the list (one 25-frame chunk after the scene
    // changes, with the slice save). The frame then, or 0 if `limit` came first.
    uint64_t run_until_base(uint64_t limit);
    uint64_t frame() const { return frame_; }
    pid_t pid() const { return process_.pid(); }
    std::string error() const { return error_; }
    void stop();  // idempotent

private:
    ControlProcess process_;
    uint64_t frame_ = 0;
    std::string error_;
};

}  // namespace remake::oracle
