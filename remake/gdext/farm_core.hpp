// FarmCore: the remake's own farm (remake/core/) as a Godot node, in place of OracleBridge
// (docs/plano-remake-cuidado.md, task 6). The clock runs on the frame's delta, at most 60 minutes a frame.
#pragma once

#include <map>

#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/string.hpp>

#include "farm.hpp"

namespace remake {

class FarmCore : public godot::Node {
    GDCLASS(FarmCore, godot::Node)

public:
    void set_species_json(const godot::String& path);
    godot::String get_species_json() const { return species_json_; }
    void set_minutes_per_second(double value) { minutes_per_second_ = value > 0.0 ? value : 0.0; }
    double get_minutes_per_second() const { return minutes_per_second_; }
    void set_paused(bool value) { paused_ = value; }
    bool get_paused() const { return paused_; }

    void start_new();                    // the slice save at the base: core::Farm::slice()
    godot::Dictionary snapshot() const;  // OracleBridge's keys ("frame" is -1), the stock and the care fields
    godot::String feed(int digimon);     // "" or the refusal: "no_food", "full", "no_such_digimon"
    godot::String clean(int digimon);    // "" or "nothing_to_clean", "no_such_digimon"
    void advance(double delta);          // what _process does with the frame's delta

    void _process(double delta) override;

protected:
    static void _bind_methods();

private:
    void emit_events(const std::vector<core::Event>& events);

    godot::String species_json_;
    std::map<uint32_t, std::pair<godot::String, godot::String>> species_;  // index -> name, sprite base
    double minutes_per_second_ = 4.8;  // 12.5 frames a minute at 60 frames a second, as the original
    bool paused_ = false;
    bool started_ = false;
    double pending_ = 0.0;  // minutes due and not played yet (the fraction); at most 60
    core::Farm farm_;
};

}  // namespace remake
