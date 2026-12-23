// The core's JSON: strict reading with positions, deterministic writing, CRC-32 (docs/plano-remake-especies-save.md,
// task 2).
#include <cstdio>
#include <string>

#include "json.hpp"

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

json::Value sample() {
    json::Value a = json::Value::array();
    a.push(int64_t(1));
    a.push(int64_t(-2));
    a.push(true);
    a.push(json::Value());
    a.push("x\xC3\xA9\n");
    json::Value v = json::Value::object();
    v.set("a", a);
    v.set("b", json::Value::object());
    return v;
}

json::Value ordered() {
    json::Value v = json::Value::object();
    v.set("b", int64_t(1));
    json::Value a = json::Value::array();
    a.push(int64_t(1));
    a.push(int64_t(2));
    v.set("a", a);
    v.set("c", json::Value::array());
    v.set("d", json::Value::object());
    return v;
}

bool refused(const std::string& text) {
    json::ParseError e;
    return !json::parse(text, &e) && !e.message.empty() && e.line >= 1 && e.column >= 1;
}

void test_round_trip() {
    const json::Value v = sample();
    const auto back = json::parse(json::write(v));
    CHECK(back && *back == v);
    const auto parsed = json::parse("{\"a\": [1, -2, true, null, \"x\\u00e9\\n\"], \"b\": {}}");
    CHECK(parsed && *parsed == v);
    CHECK(v.find("a") && v.find("a")->items().size() == 5 && v.find("zz") == nullptr);
}

void test_write_is_exact() {
    CHECK(json::write(ordered()) ==
          "{\n  \"b\": 1,\n  \"a\": [\n    1,\n    2\n  ],\n  \"c\": [],\n  \"d\": {}\n}\n");
    CHECK(json::write_canonical(ordered()) == "{\"a\":[1,2],\"b\":1,\"c\":[],\"d\":{}}");
    json::Value s = json::Value::object();
    s.set("t", "q\"\\\x01\t");
    CHECK(json::write_canonical(s) == "{\"t\":\"q\\\"\\\\\\u0001\\t\"}");
}

void test_set_replaces_and_erase() {
    json::Value v = ordered();
    v.set("b", int64_t(7));
    CHECK(v.members().size() == 4 && v.members()[0].first == "b" && v.find("b")->as_int() == 7);
    CHECK(v.erase("b") && !v.erase("b") && v.find("b") == nullptr);
}

void test_errors() {
    json::ParseError e;
    CHECK(!json::parse("{\"a\":1,}", &e) && e.line == 1 && e.column == 8);
    CHECK(!json::parse("{\"a\":\n 1.5}", &e) && e.line == 2);
    CHECK(refused("{\"a\":1,\"a\":2}"));
    CHECK(refused("\"\x01\""));
    CHECK(refused("\"\xff\""));
    CHECK(refused(std::string(65, '[') + std::string(65, ']')));
    CHECK(json::parse(std::string(64, '[') + std::string(64, ']')).has_value());
    CHECK(refused("9223372036854775808"));
    CHECK(refused("1 2"));
    CHECK(refused("{\"a\": 1 // no\n}"));
    CHECK(refused("1e3"));
    CHECK(refused("\"\\ud800\""));  // a lone surrogate
    CHECK(refused(""));
    const auto low = json::parse("-9223372036854775808");
    CHECK(low && low->as_int() == INT64_MIN);
    const auto pair = json::parse("\"\\ud83d\\ude00\"");
    CHECK(pair && pair->as_string() == "\xF0\x9F\x98\x80");
}

void test_crc32() {
    CHECK(json::crc32("123456789") == 0xCBF43926u);
    CHECK(json::crc32("") == 0u);
}

}  // namespace

int main() {
    test_round_trip();
    test_write_is_exact();
    test_set_replaces_and_erase();
    test_errors();
    test_crc32();
    if (failures) std::fprintf(stderr, "%d check(s) failed\n", failures);
    else std::printf("json: all checks passed\n");
    return failures ? 1 : 0;
}
