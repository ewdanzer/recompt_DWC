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
    const json::Value all = j(R"({"layer": "remake", "format": 1, "evolutions": [{"from": "botamon", "to": "koromon",
        "priority": 10, "requirements": [
            {"kind": "battles", "type": "vaccine", "min": 3},
            {"kind": "egg_returns", "min": 1},
            {"kind": "stat", "stat": "wisdom", "min": 50},
            {"kind": "age_days", "min": 2},
            {"kind": "personality", "value": "brave"}]}]})");
    const auto ok = s->validate(all);
    if (!ok.empty()) std::fprintf(stderr, "%s\n", describe(ok).c_str());
    CHECK(ok.empty());
    const auto luck = s->validate(j(R"({"layer": "remake", "format": 1, "evolutions": [{"from": "a", "to": "b",
        "priority": 0, "requirements": [{"kind": "stat", "stat": "luck", "min": 1}]}]})"));
    CHECK(luck.size() == 1 && luck[0].path == "evolutions[0].requirements[0]" &&
          luck[0].rule == "oneOf: no alternative matches");
    const auto no_to = s->validate(j(R"({"layer": "remake", "format": 1, "evolutions": [{"from": "a",
        "priority": 0, "requirements": []}]})"));
    CHECK(no_to.size() == 1 && no_to[0].path == "evolutions[0]" && no_to[0].rule == "required to");
}

}  // namespace

int main() {
    test_each_keyword();
    test_load_refuses_outside_the_subset();
    test_error_path_in_a_species_layer();
    test_builtin_files();
    test_evolutions();
    if (failures) std::fprintf(stderr, "%d check(s) failed\n", failures);
    else std::printf("schema: all checks passed\n");
    return failures ? 1 : 0;
}
