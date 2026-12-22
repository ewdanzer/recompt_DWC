// OracleBridge: a Godot node that runs the recompiled game (OracleClient: dwc-native --control in its own process) and
// hands its farm to the scene (docs/plano-remake-hd2d.md, M1). Development builds only.
#pragma once

#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>

#include "oracle_client.hpp"

namespace remake {

class OracleBridge : public godot::Node {
    GDCLASS(OracleBridge, godot::Node)

public:
    OracleBridge();
    ~OracleBridge() override;

    // Empty paths mean: the environment variable (DWC_NATIVE, DWC_ROM, DWC_SLICE_SAVE), else the default under the
    // repository (build/dev/dwc-native, rom/YDIE.nds, build/dev/remake/slice.sav, tests/scenarios/continue_to_base.txt).
    void set_dwc_native_path(const godot::String& path) { dwc_native_path_ = path; }
    godot::String get_dwc_native_path() const { return dwc_native_path_; }
    void set_rom_path(const godot::String& path) { rom_path_ = path; }
    godot::String get_rom_path() const { return rom_path_; }
    void set_save_path(const godot::String& path) { save_path_ = path; }
    godot::String get_save_path() const { return save_path_; }
    void set_input_script(const godot::String& path) { input_script_ = path; }
    godot::String get_input_script() const { return input_script_; }
    void set_speed(int speed);
    int get_speed() const { return speed_; }

    bool start();
    void stop();
    godot::Dictionary snapshot() const;  // empty until the first state arrives
    godot::String last_error() const;

    void _process(double delta) override;
    void _exit_tree() override;

protected:
    static void _bind_methods();

private:
    godot::String dwc_native_path_, rom_path_, save_path_, input_script_, error_;
    int speed_ = 1;
    uint64_t emitted_frame_ = UINT64_MAX;
    oracle::OracleClient client_;
};

}  // namespace remake
