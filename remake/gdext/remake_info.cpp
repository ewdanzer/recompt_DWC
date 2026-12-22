#include "remake_info.hpp"

#include <godot_cpp/core/class_db.hpp>

namespace remake {

godot::String RemakeInfo::version() const {
    return "0.1.0";
}

void RemakeInfo::_bind_methods() {
    godot::ClassDB::bind_method(godot::D_METHOD("version"), &RemakeInfo::version);
}

}  // namespace remake
