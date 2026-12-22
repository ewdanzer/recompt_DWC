// RemakeInfo: the smallest class of the remake's Godot extension; the smoke test uses it to prove the library loads.
#pragma once

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/string.hpp>

namespace remake {

class RemakeInfo : public godot::RefCounted {
    GDCLASS(RemakeInfo, godot::RefCounted)

public:
    godot::String version() const;

protected:
    static void _bind_methods();
};

}  // namespace remake
