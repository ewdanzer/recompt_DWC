// PackReader: the core's checks of art packs (core/pack.hpp) for GDScript (remake/game/scripts/art_packs.gd). It takes
// the files' bytes, so the core's strict JSON sees them as they are, and gives back integers, not Godot's floats.
#pragma once

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/variant/dictionary.hpp>
#include <godot_cpp/variant/packed_byte_array.hpp>
#include <godot_cpp/variant/vector2i.hpp>

namespace remake {

class PackReader : public godot::RefCounted {
    GDCLASS(PackReader, godot::RefCounted)

public:
    // pack.json: {"name", "version", "author", "license", "species": PackedStringArray, "music": the same,
    // "fusions": [{"a", "b", "to"}]}, or {"error": "pack.json: ..."}.
    static godot::Dictionary read_manifest(const godot::PackedByteArray& bytes);
    // anim.json for an image of width x height pixels that holds the cells at scale_hd (at 1 when `original`):
    // {"scale", "cells": [{"x", "y", "w", "h", "origin_x", "origin_y"}], "animations": [{"frames": [{"cell",
    // "duration"}]}]}, or {"error": "anim.json: ..."} (also when the cells do not fit the image).
    static godot::Dictionary read_anim(const godot::PackedByteArray& bytes, int64_t width, int64_t height,
                                       bool original);
    // The size a PNG declares in its first 24 bytes; (0, 0) when they are not a PNG's.
    static godot::Vector2i png_size(const godot::PackedByteArray& head);

protected:
    static void _bind_methods();
};

}  // namespace remake
