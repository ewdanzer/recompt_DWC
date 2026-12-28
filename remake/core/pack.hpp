// Art packs (remake/packs/README.md): third-party folders with pack.json and, per species ID,
// species/<id>/albedo.png with its anim.json, which has the extractor's format, and songs, music/<ID>.ogg. Packs come from strangers, so
// everything in them is checked here before the game uses it: the strict JSON, the schemas
// (remake/data/schema/{pack,anim}.schema.json) and the limits below. The core reads no files: the extension
// passes the bytes.
#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "fusion.hpp"

namespace remake::core {

inline constexpr int64_t kPackFormat = 1;
inline constexpr std::size_t kMaxPackTextBytes = std::size_t(1) << 20;  // pack.json and anim.json
inline constexpr std::size_t kMaxPackTextField = 200;                    // bytes of name, version, author, license
inline constexpr std::size_t kMaxPackId = 64;                            // bytes of a species' ID
inline constexpr int32_t kMaxImageSide = 8192;                           // pixels, either side

struct PackManifest {
    std::string name, version, author, license;
    std::vector<std::string> species;  // IDs, in the pack's order, each once
    std::vector<std::string> music;    // the original's songs it replaces ("SEQ_N_01"), the same way
    std::vector<Fusion> fusions;       // recipes it adds (add_fusions checks them against the game's species)
};

// nullopt and "pack.json: ..." in `error` when the text is larger than kMaxPackTextBytes, is not JSON, has a newer
// format ("format 2 is newer than this remake reads (1)"), breaks the schema, has a text field that is empty, longer
// than kMaxPackTextField or has control characters, has a species' ID longer than kMaxPackId, has neither species nor
// music nor fusions, or one of them twice.
std::optional<PackManifest> read_pack_manifest(std::string_view text, std::string& error);

struct AnimCell {
    int32_t x, y, w, h;          // original texels
    int32_t origin_x, origin_y;  // the anchor, from the cell's top left
};

struct AnimFrame {
    int32_t cell;
    int32_t duration;  // frames of 1/60 s
};

struct Anim {
    int32_t scale_hd;  // the image's pixels per original texel
    std::vector<AnimCell> cells;
    std::vector<std::vector<AnimFrame>> animations;
    // The extractor's "battle": pose ("idle", "walk", "attack", "special", "hurt", "down", "win") -> animation index
    // (docs/rom-facts.md, "Sprites dos Digimon", "Na luta"); empty when the file has none (an art pack may not).
    std::map<std::string, int32_t> battle;
};

// nullopt and "anim.json: ..." when the text is larger than kMaxPackTextBytes, is not JSON, breaks the schema, has no
// cells or no animations, has an animation without frames, a frame names a cell that does not exist, or a battle pose
// names an animation that does not exist.
std::optional<Anim> read_anim(std::string_view text, std::string& error);

// True when an image of width x height pixels holds every cell at `scale` pixels per texel and neither side is larger
// than kMaxImageSide; otherwise false and "anim.json: cells[1] falls outside the 131x80 image" in `error`.
bool cells_fit(const Anim& anim, int32_t scale, int32_t width, int32_t height, std::string& error);

struct ImageSize {
    int32_t width, height;
};

// The size a PNG declares in its first 24 bytes (signature, then the IHDR chunk), read before decoding anything;
// nullopt when they are not a PNG's or a side is 0.
std::optional<ImageSize> png_size(std::string_view head);

}  // namespace remake::core
