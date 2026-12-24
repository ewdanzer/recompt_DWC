// The schema subset the remake's data uses, and the schemas compiled into the core (docs/plano-remake-especies-save.md,
// task 3).
#include <cstdio>
#include <string>

#include "data_files.hpp"
#include "json.hpp"
#include "schema.hpp"

using namespace remake::core;

static int failures = 0;
#define CHECK(cond)                                                                    \
    do {                                                                               \
        if (!(cond)) {                                                                 \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                                                \
        }                                                                              \
    } while (0)

namespace {

json::Value j(const std::string& text) {
    const auto v = json::parse(text);
    if (!v) std::fprintf(stderr, "bad JSON in the test: %s\n", text.c_str());
    return v ? *v : json::Value();
}

std::optional<Schema> schema(const std::string& text) {
    std::string error;
    auto s = Schema::load(j(text), error);
    if (!s) std::fprintf(stderr, "schema refused: %s (%s)\n", error.c_str(), text.c_str());
    return s;
}

// The schema accepts `good` and refuses `bad`, with that path and rule as the first error.
bool accepts_refuses(const std::string& s, const std::string& good, const std::string& bad, const std::string& path,
                     const std::string& rule) {
    const auto sc = schema(s);
    if (!sc) return false;
    const auto ok = sc->validate(j(good));
    const auto errors = sc->validate(j(bad));
    if (!ok.empty()) std::fprintf(stderr, "refused %s: %s\n", good.c_str(), describe(ok).c_str());
    if (errors.empty() || errors[0].path != path || errors[0].rule != rule)
        std::fprintf(stderr, "for %s got: %s\n", bad.c_str(), describe(errors).c_str());
    return ok.empty() && !errors.empty() && errors[0].path == path && errors[0].rule == rule;
}

bool load_refused(const std::string& text, const std::string& mentions) {
    std::string error;
    const bool refused = !Schema::load(j(text), error) && error.find(mentions) != std::string::npos;
    if (!refused) std::fprintf(stderr, "Schema::load(%s): \"%s\"\n", text.c_str(), error.c_str());
    return refused;
}

void test_each_keyword() {
    CHECK(accepts_refuses(R"({"type": "integer"})", "3", "\"3\"", "", "type integer"));
    CHECK(accepts_refuses(R"({"type": ["string", "null"]})", "null", "true", "", "type string|null"));
    CHECK(accepts_refuses(R"({"type": "boolean"})", "false", "0", "", "type boolean"));
    CHECK(accepts_refuses(R"({"type": "array"})", "[]", "{}", "", "type array"));
    CHECK(accepts_refuses(R"({"type": "object", "required": ["a"]})", R"({"a": 1})", "{}", "", "required a"));
    CHECK(accepts_refuses(R"({"properties": {"a": {"type": "string"}}})", R"({"a": "x"})", R"({"a": 1})", "a",
                          "type string"));
    CHECK(accepts_refuses(R"({"properties": {"a": {}}, "additionalProperties": false})", R"({"a": 1})",
                          R"({"a": 1, "b": 2})", "", "additionalProperties b"));
    CHECK(accepts_refuses(R"({"items": {"type": "integer"}})", "[1, 2]", "[1, \"x\"]", "[1]", "type integer"));
    CHECK(accepts_refuses(R"({"enum": ["a", 2]})", "2", "\"b\"", "", "enum"));
    CHECK(accepts_refuses(R"({"const": "battles"})", "\"battles\"", "\"stat\"", "", "const"));
    CHECK(accepts_refuses(R"({"minimum": 1})", "1", "0", "", "minimum 1"));
    CHECK(accepts_refuses(R"({"maximum": 6})", "6", "7", "", "maximum 6"));
    CHECK(accepts_refuses(R"({"pattern": "^[a-z][a-z0-9_]*$"})", "\"oremon_224\"", "\"Botamon\"", "", "pattern"));
    CHECK(accepts_refuses(R"({"pattern": "^[a-z][a-z0-9_]*$"})", "\"a\"", "\"9a\"", "", "pattern"));
    CHECK(accepts_refuses(R"({"pattern": "^[0-9a-f]{16}$"})", "\"9e3779b97f4a7c15\"", "\"9E3779B97F4A7C15\"", "",
                          "pattern"));
    CHECK(accepts_refuses(R"({"pattern": "^[0-9a-f]{16}$"})", "\"0000000000000000\"", "\"00\"", "", "pattern"));
    CHECK(accepts_refuses(R"({"$defs": {"n": {"type": "integer"}}, "items": {"$ref": "#/$defs/n"}})", "[1]",
                          "[null]", "[0]", "type integer"));
    CHECK(accepts_refuses(R"({"oneOf": [{"type": "integer"}, {"type": "string"}]})", "1", "true", "",
                          "oneOf: no alternative matches"));
    CHECK(accepts_refuses(R"({"oneOf": [{"type": "integer"}, {"minimum": 0}]})", "\"x\"", "3", "",
                          "oneOf: 2 alternatives match"));
    // Annotations are allowed and change nothing.
    CHECK(accepts_refuses(R"({"$schema": "x", "$id": "y", "title": "t", "description": "d", "type": "integer"})",
                          "1", "\"1\"", "", "type integer"));
}

void test_load_refuses_outside_the_subset() {
    CHECK(load_refused(R"({"format": "date"})", "format"));
    CHECK(load_refused(R"({"pattern": "^x$"})", "pattern"));
    CHECK(load_refused(R"({"$ref": "#/$defs/nada"})", "$ref"));
    CHECK(load_refused(R"({"additionalProperties": true})", "additionalProperties"));
    CHECK(load_refused(R"({"properties": {"a": {"minLength": 1}}})", "minLength"));
    CHECK(load_refused(R"({"type": "number"})", "type"));
    CHECK(load_refused(R"({"$defs": {"a": {"$ref": "#/$defs/b"}, "b": {"$ref": "#/$defs/a"}}})", "$ref"));
}

std::optional<Schema> builtin(const char* name) {
    std::string error;
    auto s = Schema::builtin(name, error);
    if (!s) std::fprintf(stderr, "builtin %s: %s\n", name, error.c_str());
    return s;
}

void test_error_path_in_a_species_layer() {
    const auto s = builtin("species");
    CHECK(s.has_value());
    if (!s) return;
    const json::Value layer = j(R"({"layer": "base", "format": 1, "species": [
        {"id": "a", "care": {"max_satiety": 6}}, {"id": "b"}, {"id": "c", "stage": 2},
        {"id": "d", "care": {"max_satiety": 0}}]})");
    const auto errors = s->validate(layer);
    CHECK(errors.size() == 1 && errors[0].path == "species[3].care.max_satiety" && errors[0].rule == "minimum 1");
    CHECK(!s->validate(j(R"({"layer": "base", "format": 1, "species": [{"name": "x"}]})")).empty());
    CHECK(!s->validate(j(R"({"layer": "base", "format": 1, "species": [{"id": "a", "hp": 1}]})")).empty());
    CHECK(!s->validate(j(R"({"layer": "pack", "format": 1, "species": []})")).empty());
}

void test_builtin_files() {
    CHECK(builtin("species").has_value());
    CHECK(builtin("evolutions").has_value());
    CHECK(builtin("data").has_value());
    CHECK(builtin("facilities").has_value());
    CHECK(builtin("rules").has_value());
    std::string error;
    CHECK(!Schema::builtin("nothing", error) && !error.empty());
    CHECK(data_file("schema/nothing.json").empty());
    const auto species = builtin("species");
    const auto data = builtin("data");
    const auto remake_species = json::parse(data_file("remake/species.json"));
    const auto remake_data = json::parse(data_file("remake/data.json"));
    CHECK(remake_species && species && species->validate(*remake_species).empty());
    CHECK(remake_data && data && data->validate(*remake_data).empty());
    CHECK(data && data->validate(j(R"({"format": 1, "data_version": 0, "aliases": []})")).size() == 1);
}

void test_evolutions() {
    const auto s = builtin("evolutions");
    CHECK(s.has_value());
    if (!s) return;
    const json::Value all = j(R"({"layer": "remake", "format": 2, "evolutions": [{"from": "botamon", "to": "tokomon",
        "priority": 30, "default": false, "requirements": [
            {"kind": "affinity", "affinity": "holy", "min": 20},
            {"kind": "affinity", "affinity": "insect_plant", "min": -5},
            {"kind": "battles", "min": 3},
            {"kind": "win_rate", "min": 50},
            {"kind": "egg_returns", "min": 100},
            {"kind": "care_mistakes", "max": 0},
            {"kind": "stat", "stat": "wisdom", "min": 50}]},
        {"from": "botamon", "to": "numemon", "priority": 20, "default": true, "requirements": [
            {"kind": "care_mistakes", "min": 3}]}]})");
    const auto ok = s->validate(all);
    if (!ok.empty()) std::fprintf(stderr, "%s\n", describe(ok).c_str());
    CHECK(ok.empty());
    const auto luck = s->validate(j(R"({"layer": "remake", "format": 2, "evolutions": [{"from": "a", "to": "b",
        "priority": 0, "default": false, "requirements": [{"kind": "stat", "stat": "luck", "min": 1}]}]})"));
    CHECK(luck.size() == 1 && luck[0].path == "evolutions[0].requirements[0]" &&
          luck[0].rule == "oneOf: no alternative matches");
    // format 1's battles (with a type) is gone
    const auto old = s->validate(j(R"({"layer": "remake", "format": 2, "evolutions": [{"from": "a", "to": "b",
        "priority": 0, "default": false, "requirements": [{"kind": "battles", "type": "x", "min": 1}]}]})"));
    CHECK(old.size() == 1 && old[0].path == "evolutions[0].requirements[0]" &&
          old[0].rule == "oneOf: no alternative matches");
    const auto no_to = s->validate(j(R"({"layer": "remake", "format": 2, "evolutions": [{"from": "a",
        "priority": 0, "default": false, "requirements": []}]})"));
    CHECK(no_to.size() == 1 && no_to[0].path == "evolutions[0]" && no_to[0].rule == "required to");
    CHECK(!s->validate(j(R"({"layer": "remake", "format": 1, "evolutions": []})")).empty());
}

void test_species_growth_fields() {
    const auto s = builtin("species");
    CHECK(s.has_value());
    if (!s) return;
    const char* levels = R"("stat_levels": {"hp": 1, "tp": 0, "attack": 0, "defense": 0, "wisdom": 0, "speed": 0,
        "heat": 1, "cold": 0, "thunder": 0, "light": 0, "darkness": 0})";
    const auto ok = s->validate(j(std::string(R"({"layer": "base", "format": 1, "species": [{"id": "a",
        "deadline": 1440, "size": 12, )") + levels + "}]}"));
    if (!ok.empty()) std::fprintf(stderr, "%s\n", describe(ok).c_str());
    CHECK(ok.empty());
    const auto high = s->validate(j(R"({"layer": "base", "format": 1, "species": [{"id": "a", "stat_levels": {
        "hp": 25, "tp": 0, "attack": 0, "defense": 0, "wisdom": 0, "speed": 0,
        "heat": 0, "cold": 0, "thunder": 0, "light": 0, "darkness": 0}}]})"));
    CHECK(high.size() == 1 && high[0].path == "species[0].stat_levels.hp" && high[0].rule == "maximum 24");
    const auto short_levels = s->validate(j(R"({"layer": "base", "format": 1, "species": [{"id": "a",
        "stat_levels": {"hp": 1}}]})"));
    CHECK(!short_levels.empty());
}

void test_facilities() {
    const auto s = builtin("facilities");
    CHECK(s.has_value());
    if (!s) return;
    const auto ok = s->validate(j(R"({"layer": "base", "format": 1, "facilities": [
        {"id": "empty_lot", "index": 0, "name": "Empty Lot",
         "outcomes": [{"weight": 70, "gains": [{"category": "defense", "amount": 5}, {"category": "attack", "amount": -4}]},
                      {"weight": 20, "gains": [{"category": "insect_plant", "amount": 6}]},
                      {"weight": 10, "gains": [{"category": "light", "amount": 6}]}],
         "effects": [{"kind": "satiety", "amount": -1}, {"kind": "hp", "amount": -120},
                     {"kind": "fatigue", "amount": 1}, {"kind": "battles", "amount": 1}]},
        {"id": "mini_ice", "index": 35, "name": "Mini Ice", "outcomes": [], "effects": []}]})"));
    if (!ok.empty()) std::fprintf(stderr, "%s\n", describe(ok).c_str());
    CHECK(ok.empty());
    const auto luck = s->validate(j(R"({"layer": "base", "format": 1, "facilities": [{"id": "a", "index": 0,
        "name": "A", "outcomes": [{"weight": 70, "gains": [{"category": "luck", "amount": 1}]}], "effects": []}]})"));
    CHECK(luck.size() == 1 && luck[0].path == "facilities[0].outcomes[0].gains[0].category" && luck[0].rule == "enum");
    const auto effect = s->validate(j(R"({"layer": "base", "format": 1, "facilities": [{"id": "a", "index": 0,
        "name": "A", "outcomes": [], "effects": [{"kind": "mood", "amount": 1}]}]})"));
    CHECK(effect.size() == 1 && effect[0].path == "facilities[0].effects[0].kind");
}

std::string rules_text(bool with_holy) {
    const char* categories[] = {"virus", "vaccine", "data", "dragon", "beast", "aquatic", "bird", "machine", "holy",
                                "insect_plant", "dark", "heat", "cold", "thunder", "light", "darkness", "hp", "tp",
                                "attack", "defense", "wisdom", "speed", "effect_satiety", "effect_hp",
                                "effect_battles", "effect_fatigue"};
    std::string modifiers;
    for (const char* c : categories) {
        if (!with_holy && std::string(c) == "holy") continue;
        if (!modifiers.empty()) modifiers += ", ";
        modifiers += std::string("\"") + c + R"(": {"summer": 2, "winter": 0, "level1": 2, "level2": 3, "jitter": 4})";
    }
    return std::string(R"({"layer": "base", "format": 1,
        "stat_table": [{"hp": 200, "tp": 10, "attack": 10, "defense": 10, "wisdom": 10, "speed": 10, "ap": 10}],
        "ranks": [{"max_stage": 3, "capacity": 64}],
        "extension_by_stage": [0, 5760],
        "modifiers": {)") + modifiers + "}}";
}

void test_rules() {
    const auto s = builtin("rules");
    CHECK(s.has_value());
    if (!s) return;
    const auto ok = s->validate(j(rules_text(true)));
    if (!ok.empty()) std::fprintf(stderr, "%s\n", describe(ok).c_str());
    CHECK(ok.empty());
    const auto no_holy = s->validate(j(rules_text(false)));
    CHECK(no_holy.size() == 1 && no_holy[0].path == "modifiers" && no_holy[0].rule == "required holy");
}

}  // namespace

int main() {
    test_each_keyword();
    test_load_refuses_outside_the_subset();
    test_error_path_in_a_species_layer();
    test_builtin_files();
    test_evolutions();
    test_species_growth_fields();
    test_facilities();
    test_rules();
    if (failures) std::fprintf(stderr, "%d check(s) failed\n", failures);
    else std::printf("schema: all checks passed\n");
    return failures ? 1 : 0;
}
