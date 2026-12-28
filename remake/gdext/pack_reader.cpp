#include "pack_reader.hpp"

#include <cstdint>
#include <string>
#include <string_view>

#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/array.hpp>
#include <godot_cpp/variant/packed_string_array.hpp>

#include "pack.hpp"

namespace remake {

namespace {

std::string_view view(const godot::PackedByteArray& bytes) {
    return {reinterpret_cast<const char*>(bytes.ptr()), size_t(bytes.size())};
}

godot::String utf8(const std::string& s) {
    return godot::String::utf8(s.c_str(), int64_t(s.size()));
}

godot::Dictionary error_of(const std::string& error) {
    godot::Dictionary out;
    out["error"] = utf8(error);
    return out;
}

}  // namespace

godot::Dictionary PackReader::read_manifest(const godot::PackedByteArray& bytes) {
    std::string error;
    const auto m = core::read_pack_manifest(view(bytes), error);
    if (!m) return error_of(error);
    godot::Dictionary out;
    out["name"] = utf8(m->name);
    out["version"] = utf8(m->version);
    out["author"] = utf8(m->author);
    out["license"] = utf8(m->license);
    godot::PackedStringArray species;
    for (const std::string& id : m->species) species.push_back(utf8(id));
    out["species"] = species;
    godot::PackedStringArray music;
    for (const std::string& id : m->music) music.push_back(utf8(id));
    out["music"] = music;
    godot::Array fusions;
    for (const core::Fusion& f : m->fusions) {
        godot::Dictionary one;
        one["a"] = utf8(f.a);
        one["b"] = utf8(f.b);
        one["to"] = utf8(f.to);
        fusions.push_back(one);
    }
    out["fusions"] = fusions;
    return out;
}

godot::Dictionary PackReader::read_anim(const godot::PackedByteArray& bytes, int64_t width, int64_t height,
                                        bool original) {
    std::string error;
    const auto a = core::read_anim(view(bytes), error);
    if (!a) return error_of(error);
    const int32_t scale = original ? 1 : a->scale_hd;
    // Anything beyond int32 is far beyond kMaxImageSide, which cells_fit refuses with the size.
    const auto side = [](int64_t v) { return int32_t(v < 0 ? 0 : v > INT32_MAX ? INT32_MAX : v); };
    if (!core::cells_fit(*a, scale, side(width), side(height), error)) return error_of(error);

    godot::Dictionary out;
    out["scale"] = scale;
    godot::Array cells;
    for (const core::AnimCell& c : a->cells) {
        godot::Dictionary cell;
        cell["x"] = c.x;
        cell["y"] = c.y;
        cell["w"] = c.w;
        cell["h"] = c.h;
        cell["origin_x"] = c.origin_x;
        cell["origin_y"] = c.origin_y;
        cells.push_back(cell);
    }
    out["cells"] = cells;
    godot::Array animations;
    for (const auto& frames : a->animations) {
        godot::Array list;
        for (const core::AnimFrame& f : frames) {
            godot::Dictionary frame;
            frame["cell"] = f.cell;
            frame["duration"] = f.duration;
            list.push_back(frame);
        }
        godot::Dictionary animation;
        animation["frames"] = list;
        animations.push_back(animation);
    }
    out["animations"] = animations;
    godot::Dictionary battle;  // pose -> animation index; empty without the extractor's "battle"
    for (const auto& [pose, index] : a->battle) battle[godot::String::utf8(pose.c_str())] = index;
    out["battle"] = battle;
    return out;
}

godot::Vector2i PackReader::png_size(const godot::PackedByteArray& head) {
    const auto size = core::png_size(view(head));
    return size ? godot::Vector2i(size->width, size->height) : godot::Vector2i();
}

void PackReader::_bind_methods() {
    using godot::D_METHOD;
    godot::ClassDB::bind_static_method("PackReader", D_METHOD("read_manifest", "bytes"), &PackReader::read_manifest);
    godot::ClassDB::bind_static_method("PackReader", D_METHOD("read_anim", "bytes", "width", "height", "original"),
                                       &PackReader::read_anim);
    godot::ClassDB::bind_static_method("PackReader", D_METHOD("png_size", "head"), &PackReader::png_size);
}

}  // namespace remake
