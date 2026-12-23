// JSON for the remake's data and saves (docs/desenho-remake-especies-save.md): a strict reader that says where a text
// goes wrong, a writer whose output depends only on the value, and CRC-32. Numbers are 64-bit integers: the remake's
// data has no fractions.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace remake::core::json {

class Value {  // null, bool, int64, string, array, object (members kept in order)
public:
    enum class Type { Null, Bool, Int, String, Array, Object };

    Value() = default;
    Value(bool b) : type_(Type::Bool), bool_(b) {}
    Value(int64_t i) : type_(Type::Int), int_(i) {}
    Value(std::string s) : type_(Type::String), string_(std::move(s)) {}
    Value(const char* s) : Value(std::string(s)) {}
    static Value array();
    static Value object();

    Type type() const { return type_; }
    // A value of another type gives false, 0 or empty.
    bool as_bool() const { return type_ == Type::Bool && bool_; }
    int64_t as_int() const { return type_ == Type::Int ? int_ : 0; }
    const std::string& as_string() const;
    const std::vector<Value>& items() const { return items_; }
    void push(Value v);  // makes the value an array when it is not one
    const std::vector<std::pair<std::string, Value>>& members() const { return members_; }
    const Value* find(std::string_view key) const;  // nullptr when absent or not an object
    void set(std::string key, Value v);             // replaces the member, or appends it
    bool erase(std::string_view key);

    bool operator==(const Value& other) const;  // objects compare their members in order

private:
    Type type_ = Type::Null;
    bool bool_ = false;
    int64_t int_ = 0;
    std::string string_;
    std::vector<Value> items_;
    std::vector<std::pair<std::string, Value>> members_;
};

struct ParseError {
    size_t line = 0, column = 0;  // 1-based; the column counts bytes
    std::string message;
};

// Refuses (nullopt, and `error` when given): trailing commas, comments, repeated keys, numbers with a fraction or an
// exponent or outside int64, nesting deeper than 64, invalid UTF-8, unescaped control characters, anything after
// the value.
std::optional<Value> parse(std::string_view text, ParseError* error = nullptr);

std::string write(const Value&);            // 2-space indent, members in order, one element per line, ends in '\n'
std::string write_canonical(const Value&);  // members sorted by key (bytes), no whitespace
uint32_t crc32(std::string_view bytes);     // IEEE 802.3, as zlib's crc32

}  // namespace remake::core::json
