// Entry point of the remake's Godot extension (remake/game/dwc_remake.gdextension names dwc_remake_library_init).
#include <gdextension_interface.h>

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/core/defs.hpp>
#include <godot_cpp/godot.hpp>

#include "battle_core.hpp"
#include "hunt_core.hpp"
#include "farm_core.hpp"
#include "oracle_bridge.hpp"
#include "pack_reader.hpp"
#include "remake_info.hpp"

namespace {

void initialize(godot::ModuleInitializationLevel level) {
    if (level != godot::MODULE_INITIALIZATION_LEVEL_SCENE) {
        return;
    }
    GDREGISTER_CLASS(remake::RemakeInfo);
    GDREGISTER_CLASS(remake::OracleBridge);
    GDREGISTER_CLASS(remake::FarmCore);
    GDREGISTER_CLASS(remake::BattleCore);
    GDREGISTER_CLASS(remake::HuntCore);
    GDREGISTER_CLASS(remake::PackReader);
}

void uninitialize(godot::ModuleInitializationLevel) {}

}  // namespace

extern "C" GDExtensionBool GDE_EXPORT dwc_remake_library_init(GDExtensionInterfaceGetProcAddress get_proc_address,
                                                              GDExtensionClassLibraryPtr library,
                                                              GDExtensionInitialization* initialization) {
    godot::GDExtensionBinding::InitObject init(get_proc_address, library, initialization);
    init.register_initializer(initialize);
    init.register_terminator(uninitialize);
    init.set_minimum_library_initialization_level(godot::MODULE_INITIALIZATION_LEVEL_SCENE);
    return init.init();
}
