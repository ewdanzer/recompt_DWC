#include "schema.hpp"

#include <set>

#include "data_files.hpp"

namespace remake::core {

namespace {

constexpr std::string_view kIdPattern = "^[a-z][a-z0-9_]*$";
constexpr std::string_view kHex64Pattern = "^[0-9a-f]{16}$";  // a 64-bit number (the farm's generator)
constexpr std::string_view kRefPrefix = "#/$defs/";

const std::set<std::string_view> kKeywords = {
    "$schema", "$id",  "title", "description", "$defs",   "$ref",    "type",    "required",
    "properties", "additionalProperties", "items", "enum", "const", "minimum", "maximum", "minItems", "maxItems", "oneOf",
    "pattern"};
const std::set<std::string_view> kTypes = {"null", "boolean", "integer", "string", "array", "object"};

bool is_id(const std::string& s) {
    if (s.empty() || s[0] < 'a' || s[0] > 'z') return false;
    for (const char c : s)
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_')) return false;
    return true;
}

bool is_hex64(const std::string& s) {
    if (s.size() != 16) return false;
    for (const char c : s)
        if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    return true;
}

bool matches(const std::string& pattern, const std::string& s) {
    return pattern == kIdPattern ? is_id(s) : is_hex64(s);
}

std::string type_name(json::Value::Type t) {
    switch (t) {
    case json::Value::Type::Null: return "null";
    case json::Value::Type::Bool: return "boolean";
    case json::Value::Type::Int: return "integer";
    case json::Value::Type::String: return "string";
    case json::Value::Type::Array: return "array";
    case json::Value::Type::Object: return "object";
    }
    return "";
}

std::string join(const std::string& path, const std::string& member) {
    return path.empty() ? member : path + "." + member;
}

// Checks one schema object (and everything under it) against the subset.
bool check(const json::Value& s, const json::Value& root, const std::string& where, std::string& error) {
    if (s.type() != json::Value::Type::Object) {
        error = where + ": a schema must be an object";
        return false;
    }
    const auto bad = [&](const std::string& what) {
        error = (where.empty() ? std::string("(root)") : where) + ": " + what;
        return false;
    };
    for (const auto& [key, v] : s.members()) {
        if (!kKeywords.count(key)) return bad("keyword " + key + " is outside the subset");
        if (key == "$schema" || key == "$id" || key == "title" || key == "description") {
            if (v.type() != json::Value::Type::String) return bad(key + " must be a string");
        } else if (key == "$defs") {
            if (where != "") return bad("$defs only at the root");
            if (v.type() != json::Value::Type::Object) return bad("$defs must be an object");
            for (const auto& [name, def] : v.members())
                if (!check(def, root, "$defs." + name, error)) return false;
        } else if (key == "$ref") {
            const std::string& ref = v.as_string();
            const json::Value* defs = root.find("$defs");
            if (ref.compare(0, kRefPrefix.size(), kRefPrefix) != 0 || !defs ||
                !defs->find(std::string_view(ref).substr(kRefPrefix.size())))
                return bad("$ref " + ref + " does not exist (only #/$defs/<name>)");
        } else if (key == "type") {
            std::vector<json::Value> names;
            if (v.type() == json::Value::Type::Array) names = v.items();
            else names.push_back(v);
            if (names.empty()) return bad("type is empty");
            for (const auto& n : names)
                if (!kTypes.count(n.as_string())) return bad("type " + n.as_string() + " is outside the subset");
        } else if (key == "required") {
            if (v.type() != json::Value::Type::Array) return bad("required must be a list");
            for (const auto& n : v.items())
                if (n.type() != json::Value::Type::String) return bad("required must list strings");
        } else if (key == "properties") {
            if (v.type() != json::Value::Type::Object) return bad("properties must be an object");
            for (const auto& [name, sub] : v.members())
                if (!check(sub, root, join(where, name), error)) return false;
        } else if (key == "additionalProperties") {
            if (v.type() != json::Value::Type::Bool || v.as_bool()) return bad("additionalProperties must be false");
        } else if (key == "items") {
            if (!check(v, root, where + "[]", error)) return false;
        } else if (key == "enum") {
            if (v.type() != json::Value::Type::Array || v.items().empty()) return bad("enum must be a list");
        } else if (key == "minimum" || key == "maximum") {
            if (v.type() != json::Value::Type::Int) return bad(key + " must be an integer");
        } else if (key == "minItems" || key == "maxItems") {
            if (v.type() != json::Value::Type::Int || v.as_int() < 0) return bad(key + " must be a count");
        } else if (key == "oneOf") {
            if (v.type() != json::Value::Type::Array || v.items().empty()) return bad("oneOf must be a list");
            for (size_t i = 0; i < v.items().size(); i++)
                if (!check(v.items()[i], root, where + "|" + std::to_string(i), error)) return false;
        } else if (key == "pattern") {
            if (v.as_string() != kIdPattern && v.as_string() != kHex64Pattern)
                return bad("pattern " + v.as_string() + " is outside the subset");
        }
    }
    return true;
}

const json::Value* resolve(const json::Value& root, const std::string& ref) {
    const json::Value* defs = root.find("$defs");
    return defs ? defs->find(std::string_view(ref).substr(kRefPrefix.size())) : nullptr;
}

void validate_at(const json::Value& s, const json::Value& root, const json::Value& doc, const std::string& path,
                 std::vector<SchemaError>& out) {
    if (const json::Value* ref = s.find("$ref")) {
        if (const json::Value* target = resolve(root, ref->as_string())) validate_at(*target, root, doc, path, out);
    }
    if (const json::Value* type = s.find("type")) {
        std::vector<json::Value> names;
        if (type->type() == json::Value::Type::Array) names = type->items();
        else names.push_back(*type);
        bool match = false;
        std::string rule = "type ";
        for (size_t i = 0; i < names.size(); i++) {
            match = match || names[i].as_string() == type_name(doc.type());
            rule += (i ? "|" : "") + names[i].as_string();
        }
        if (!match) {
            out.push_back({path, rule});
            return;  // the other rules would only repeat it
        }
    }
    if (const json::Value* values = s.find("enum")) {
        bool found = false;
        for (const auto& v : values->items()) found = found || v == doc;
        if (!found) out.push_back({path, "enum"});
    }
    if (const json::Value* c = s.find("const"); c && !(*c == doc)) out.push_back({path, "const"});
    if (doc.type() == json::Value::Type::Int) {
        if (const json::Value* m = s.find("minimum"); m && doc.as_int() < m->as_int())
            out.push_back({path, "minimum " + std::to_string(m->as_int())});
        if (const json::Value* m = s.find("maximum"); m && doc.as_int() > m->as_int())
            out.push_back({path, "maximum " + std::to_string(m->as_int())});
    }
    if (const json::Value* p = s.find("pattern");
        p && doc.type() == json::Value::Type::String && !matches(p->as_string(), doc.as_string()))
        out.push_back({path, "pattern"});
    if (doc.type() == json::Value::Type::Object) {
        if (const json::Value* required = s.find("required"))
            for (const auto& name : required->items())
                if (!doc.find(name.as_string())) out.push_back({path, "required " + name.as_string()});
        const json::Value* properties = s.find("properties");
        if (const json::Value* extra = s.find("additionalProperties"); extra && !extra->as_bool())
            for (const auto& [name, v] : doc.members())
                if (!properties || !properties->find(name)) out.push_back({path, "additionalProperties " + name});
        if (properties)
            for (const auto& [name, sub] : properties->members())
                if (const json::Value* member = doc.find(name)) validate_at(sub, root, *member, join(path, name), out);
    }
    if (doc.type() == json::Value::Type::Array) {
        const int64_t count = int64_t(doc.items().size());
        if (const json::Value* m = s.find("minItems"); m && count < m->as_int())
            out.push_back({path, "minItems " + std::to_string(m->as_int())});
        if (const json::Value* m = s.find("maxItems"); m && count > m->as_int())
            out.push_back({path, "maxItems " + std::to_string(m->as_int())});
        if (const json::Value* items = s.find("items"))
            for (size_t i = 0; i < doc.items().size(); i++)
                validate_at(*items, root, doc.items()[i], path + "[" + std::to_string(i) + "]", out);
    }
    if (const json::Value* alternatives = s.find("oneOf")) {
        int matches = 0;
        for (const auto& alt : alternatives->items()) {
            std::vector<SchemaError> errors;
            validate_at(alt, root, doc, path, errors);
            matches += errors.empty();
        }
        if (matches == 0) out.push_back({path, "oneOf: no alternative matches"});
        else if (matches > 1) out.push_back({path, "oneOf: " + std::to_string(matches) + " alternatives match"});
    }
}

// A $ref chain that never reaches a schema with something else in it would never end.
bool refs_end(const json::Value& root, std::string& error) {
    const json::Value* defs = root.find("$defs");
    if (!defs) return true;
    for (const auto& [name, def] : defs->members()) {
        std::set<const json::Value*> seen;
        const json::Value* at = &def;
        while (at && at->members().size() == 1 && at->find("$ref")) {
            if (!seen.insert(at).second) {
                error = "$defs." + name + ": $ref leads only to $refs";
                return false;
            }
            at = resolve(root, at->find("$ref")->as_string());
        }
    }
    return true;
}

}  // namespace

std::optional<Schema> Schema::load(const json::Value& schema, std::string& error) {
    if (!check(schema, schema, "", error) || !refs_end(schema, error)) return std::nullopt;
    Schema s;
    s.root_ = schema;
    return s;
}

std::optional<Schema> Schema::builtin(std::string_view name, std::string& error) {
    const std::string path = "schema/" + std::string(name) + ".schema.json";
    const std::string_view text = data_file(path);
    if (text.empty()) {
        error = "no compiled-in " + path;
        return std::nullopt;
    }
    json::ParseError parse_error;
    const auto value = json::parse(text, &parse_error);
    if (!value) {
        error = path + ":" + std::to_string(parse_error.line) + ":" + std::to_string(parse_error.column) + ": " +
                parse_error.message;
        return std::nullopt;
    }
    std::optional<Schema> s = load(*value, error);
    if (!s) error = path + ": " + error;
    return s;
}

std::vector<SchemaError> Schema::validate(const json::Value& doc) const {
    std::vector<SchemaError> out;
    validate_at(root_, root_, doc, "", out);
    return out;
}

std::string describe(const std::vector<SchemaError>& errors) {
    std::string out;
    for (const auto& e : errors) {
        if (!out.empty()) out += "; ";
        out += (e.path.empty() ? std::string("(root)") : e.path) + ": " + e.rule;
    }
    return out;
}

std::optional<json::Value> read_layer(std::string_view text, std::string_view schema_name, std::string_view label,
                                      std::string& error) {
    json::ParseError parse_error;
    const auto value = json::parse(text, &parse_error);
    if (!value) {
        error = std::string(label) + ": line " + std::to_string(parse_error.line) + " column " +
                std::to_string(parse_error.column) + ": " + parse_error.message;
        return std::nullopt;
    }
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

}  // namespace remake::core
