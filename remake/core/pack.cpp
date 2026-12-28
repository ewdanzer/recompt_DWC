#include "pack.hpp"

#include <algorithm>
#include <set>

#include "json.hpp"
#include "schema.hpp"

namespace remake::core {

namespace {

// Parses `text` and validates it with the built-in schema `schema_name`; nullopt with "<label>: ..." in `error`.
// `before_schema` may refuse the parsed value first (with a clearer message than the schema's).
template <typename Check>
std::optional<json::Value> read_checked(std::string_view text, const char* schema_name, const char* label,
                                        std::string& error, Check before_schema) {
    if (text.size() > kMaxPackTextBytes) {
        error = std::string(label) + ": larger than " + std::to_string(kMaxPackTextBytes) + " bytes";
        return std::nullopt;
    }
    json::ParseError parse_error;
    auto value = json::parse(text, &parse_error);
    if (!value) {
        error = std::string(label) + ": line " + std::to_string(parse_error.line) + " column " +
                std::to_string(parse_error.column) + ": " + parse_error.message;
        return std::nullopt;
    }
    if (!before_schema(*value, error)) return std::nullopt;
    std::string schema_error;
    const auto schema = Schema::builtin(schema_name, schema_error);
    if (!schema) {
        error = std::string(label) + ": " + schema_error;
        return std::nullopt;
    }
    const auto errors = schema->validate(*value);
    if (!errors.empty()) {
        error = std::string(label) + ": " + describe(errors);
        return std::nullopt;
    }
    return value;
}

// Empty, too long or with a control character (bytes below 0x20 and 0x7F): the error, else "".
std::string text_field_problem(const std::string& field, const std::string& value) {
    if (value.empty()) return "pack.json: " + field + " is empty";
    if (value.size() > kMaxPackTextField)
        return "pack.json: " + field + " is longer than " + std::to_string(kMaxPackTextField) + " bytes";
    for (const unsigned char c : value)
        if (c < 0x20 || c == 0x7F) return "pack.json: " + field + " has a control character";
    return "";
}

// "SEQ_" and then capitals, digits or '_', at least one: the ID names a file.
bool is_song_id(const std::string& id) {
    return id.size() > 4 && id.compare(0, 4, "SEQ_") == 0 &&
           id.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") == std::string::npos;
}

int32_t int_of(const json::Value& object, const char* key) {
    return int32_t(object.find(key)->as_int());
}

}  // namespace

std::optional<PackManifest> read_pack_manifest(std::string_view text, std::string& error) {
    const auto value = read_checked(text, "pack", "pack.json", error, [](const json::Value& v, std::string& e) {
        const json::Value* format = v.find("format");
        if (format && format->type() == json::Value::Type::Int && format->as_int() > kPackFormat) {
            e = "pack.json: format " + std::to_string(format->as_int()) + " is newer than this remake reads (" +
                std::to_string(kPackFormat) + ")";
            return false;
        }
        return true;
    });
    if (!value) return std::nullopt;

    PackManifest m;
    m.name = value->find("name")->as_string();
    m.version = value->find("version")->as_string();
    m.author = value->find("author")->as_string();
    m.license = value->find("license")->as_string();
    for (const auto& [field, text_value] : {std::pair<const char*, const std::string*>{"name", &m.name},
                                            {"version", &m.version},
                                            {"author", &m.author},
                                            {"license", &m.license}}) {
        if (std::string problem = text_field_problem(field, *text_value); !problem.empty()) {
            error = problem;
            return std::nullopt;
        }
    }
    for (const auto& [field, list] : {std::pair<const char*, std::vector<std::string>*>{"species", &m.species},
                                      {"music", &m.music}}) {
        const json::Value* ids = value->find(field);
        if (!ids) continue;
        std::set<std::string> seen;
        for (const auto& id : ids->items()) {
            if (!seen.insert(id.as_string()).second) {
                error = "pack.json: " + std::string(field) + " lists " + id.as_string() + " twice";
                return std::nullopt;
            }
            list->push_back(id.as_string());
        }
    }
    for (const std::string& id : m.music)
        if (!is_song_id(id)) {
            error = "pack.json: music has \"" + id + "\", which is not a song's ID";
            return std::nullopt;
        }
    // An ID ends up in the lines that the game shows.
    const auto short_id = [&error](const std::string& id, const char* field, size_t i) {
        if (id.size() > kMaxPackId)
            error = "pack.json: " + std::string(field) + "[" + std::to_string(i) + "]: an ID longer than " +
                    std::to_string(kMaxPackId) + " bytes";
        return id.size() <= kMaxPackId;
    };
    for (size_t i = 0; i < m.species.size(); i++)
        if (!short_id(m.species[i], "species", i)) return std::nullopt;
    if (const json::Value* list = value->find("fusions"))
        for (const auto& item : list->items()) {
            Fusion f{item.find("a")->as_string(), item.find("b")->as_string(), item.find("to")->as_string()};
            for (const std::string* id : {&f.a, &f.b, &f.to})
                if (!short_id(*id, "fusions", m.fusions.size())) return std::nullopt;
            const bool repeats = std::any_of(m.fusions.begin(), m.fusions.end(), [&](const Fusion& g) {
                return (g.a == f.a && g.b == f.b) || (g.a == f.b && g.b == f.a);
            });
            if (f.a == f.b || repeats) {
                error = "pack.json: fusions[" + std::to_string(m.fusions.size()) + "]: " +
                        (repeats ? "the pair repeats" : "a species with itself");
                return std::nullopt;
            }
            m.fusions.push_back(std::move(f));
        }
    if (m.species.empty() && m.music.empty() && m.fusions.empty()) {
        error = "pack.json: species is empty";
        return std::nullopt;
    }
    return m;
}

std::optional<Anim> read_anim(std::string_view text, std::string& error) {
    const auto value =
        read_checked(text, "anim", "anim.json", error, [](const json::Value&, std::string&) { return true; });
    if (!value) return std::nullopt;

    Anim a;
    a.scale_hd = int_of(*value, "scale_hd");
    for (const auto& c : value->find("cells")->items())
        a.cells.push_back({int_of(c, "x"), int_of(c, "y"), int_of(c, "w"), int_of(c, "h"), int_of(c, "origin_x"),
                           int_of(c, "origin_y")});
    if (a.cells.empty()) {
        error = "anim.json: cells is empty";
        return std::nullopt;
    }
    const auto& animations = value->find("animations")->items();
    if (animations.empty()) {
        error = "anim.json: animations is empty";
        return std::nullopt;
    }
    for (std::size_t i = 0; i < animations.size(); i++) {
        const auto& frames = animations[i].find("frames")->items();
        const std::string at = "anim.json: animations[" + std::to_string(i) + "].frames";
        if (frames.empty()) {
            error = at + " is empty";
            return std::nullopt;
        }
        std::vector<AnimFrame> list;
        for (std::size_t f = 0; f < frames.size(); f++) {
            const int32_t cell = int_of(frames[f], "cell");
            if (std::size_t(cell) >= a.cells.size()) {
                error = at + "[" + std::to_string(f) + "].cell: no cell " + std::to_string(cell);
                return std::nullopt;
            }
            list.push_back({cell, int_of(frames[f], "duration")});
        }
        a.animations.push_back(std::move(list));
    }
    if (const json::Value* battle = value->find("battle")) {
        for (const auto& [pose, index] : battle->members()) {
            if (std::size_t(index.as_int()) >= a.animations.size()) {
                error = "anim.json: battle." + pose + ": no animation " + std::to_string(index.as_int());
                return std::nullopt;
            }
            a.battle[pose] = int32_t(index.as_int());
        }
    }
    return a;
}

bool cells_fit(const Anim& anim, int32_t scale, int32_t width, int32_t height, std::string& error) {
    const std::string size = std::to_string(width) + "x" + std::to_string(height);
    if (width > kMaxImageSide || height > kMaxImageSide) {
        error = "the " + size + " image is larger than " + std::to_string(kMaxImageSide) + " pixels on a side";
        return false;
    }
    for (std::size_t i = 0; i < anim.cells.size(); i++) {
        const AnimCell& c = anim.cells[i];
        // 64-bit: x + w is at most 16384 texels, times a scale of at most 16.
        if (int64_t(c.x + c.w) * scale > width || int64_t(c.y + c.h) * scale > height) {
            error = "anim.json: cells[" + std::to_string(i) + "] falls outside the " + size + " image";
            return false;
        }
    }
    return true;
}

std::optional<ImageSize> png_size(std::string_view head) {
    static constexpr std::string_view kSignature("\x89PNG\r\n\x1a\n", 8);
    if (head.size() < 24 || head.substr(0, 8) != kSignature || head.substr(12, 4) != "IHDR") return std::nullopt;
    const auto be32 = [&](std::size_t at) {
        return uint32_t(uint8_t(head[at])) << 24 | uint32_t(uint8_t(head[at + 1])) << 16 |
               uint32_t(uint8_t(head[at + 2])) << 8 | uint32_t(uint8_t(head[at + 3]));
    };
    const uint32_t w = be32(16), h = be32(20);
    // The PNG limit is 2^31 - 1; anything that large is refused later by cells_fit anyway.
    if (w == 0 || h == 0 || w > 0x7FFFFFFFu || h > 0x7FFFFFFFu) return std::nullopt;
    return ImageSize{int32_t(w), int32_t(h)};
}

}  // namespace remake::core
