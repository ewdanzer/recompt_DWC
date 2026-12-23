#include "json.hpp"

#include <algorithm>
#include <array>

namespace remake::core::json {

Value Value::array() {
    Value v;
    v.type_ = Type::Array;
    return v;
}

Value Value::object() {
    Value v;
    v.type_ = Type::Object;
    return v;
}

const std::string& Value::as_string() const {
    static const std::string empty;
    return type_ == Type::String ? string_ : empty;
}

void Value::push(Value v) {
    if (type_ != Type::Array) *this = array();
    items_.push_back(std::move(v));
}

const Value* Value::find(std::string_view key) const {
    if (type_ != Type::Object) return nullptr;
    for (const auto& [k, v] : members_)
        if (k == key) return &v;
    return nullptr;
}

void Value::set(std::string key, Value v) {
    if (type_ != Type::Object) *this = object();
    for (auto& [k, old] : members_)
        if (k == key) {
            old = std::move(v);
            return;
        }
    members_.emplace_back(std::move(key), std::move(v));
}

bool Value::erase(std::string_view key) {
    const auto it = std::find_if(members_.begin(), members_.end(), [&](const auto& m) { return m.first == key; });
    if (type_ != Type::Object || it == members_.end()) return false;
    members_.erase(it);
    return true;
}

bool Value::operator==(const Value& o) const {
    if (type_ != o.type_) return false;
    switch (type_) {
    case Type::Null: return true;
    case Type::Bool: return bool_ == o.bool_;
    case Type::Int: return int_ == o.int_;
    case Type::String: return string_ == o.string_;
    case Type::Array: return items_ == o.items_;
    case Type::Object: return members_ == o.members_;
    }
    return false;
}

namespace {

constexpr int kMaxDepth = 64;

class Parser {
public:
    explicit Parser(std::string_view text) : text_(text) {}

    std::optional<Value> document(ParseError* error) {
        std::optional<Value> v;
        skip_space();
        v = value(0);
        if (v) {
            skip_space();
            if (pos_ != text_.size()) v = fail("unexpected text after the value");
        }
        if (!v && error) *error = error_;
        return v;
    }

private:
    std::nullopt_t fail(const std::string& message) {
        if (error_.message.empty()) {
            size_t line = 1, column = 1;
            for (size_t i = 0; i < pos_ && i < text_.size(); i++) {
                if (text_[i] == '\n') {
                    line++;
                    column = 1;
                } else {
                    column++;
                }
            }
            error_ = ParseError{line, column, message};
        }
        return std::nullopt;
    }

    bool at_end() const { return pos_ >= text_.size(); }
    char peek() const { return at_end() ? '\0' : text_[pos_]; }

    void skip_space() {
        while (!at_end() && (peek() == ' ' || peek() == '\t' || peek() == '\n' || peek() == '\r')) pos_++;
    }

    bool literal(std::string_view word) {
        if (text_.substr(pos_, word.size()) != word) return false;
        pos_ += word.size();
        return true;
    }

    std::optional<Value> value(int depth) {
        if (at_end()) return fail("unexpected end of the text");
        const char c = peek();
        if (c == '{' || c == '[') {
            if (depth >= kMaxDepth) return fail("nested deeper than 64");
            return c == '{' ? object(depth + 1) : array(depth + 1);
        }
        if (c == '"') {
            std::optional<std::string> s = string();
            if (!s) return std::nullopt;
            return Value(std::move(*s));
        }
        if (c == '-' || (c >= '0' && c <= '9')) return number();
        if (literal("true")) return Value(true);
        if (literal("false")) return Value(false);
        if (literal("null")) return Value();
        if (c == '/') return fail("comments are not JSON");
        return fail("unexpected character");
    }

    std::optional<Value> object(int depth) {
        pos_++;  // '{'
        Value v = Value::object();
        skip_space();
        if (peek() == '}') {
            pos_++;
            return v;
        }
        for (;;) {
            skip_space();
            if (peek() != '"') return fail(peek() == '}' ? "trailing comma" : "expected a key in quotes");
            std::optional<std::string> key = string();
            if (!key) return std::nullopt;
            if (v.find(*key)) return fail("repeated key \"" + *key + "\"");
            skip_space();
            if (peek() != ':') return fail("expected ':'");
            pos_++;
            skip_space();
            std::optional<Value> member = value(depth);
            if (!member) return std::nullopt;
            v.set(std::move(*key), std::move(*member));
            skip_space();
            if (peek() == ',') {
                pos_++;
                continue;
            }
            if (peek() == '}') {
                pos_++;
                return v;
            }
            return fail(peek() == '/' ? "comments are not JSON" : "expected ',' or '}'");
        }
    }

    std::optional<Value> array(int depth) {
        pos_++;  // '['
        Value v = Value::array();
        skip_space();
        if (peek() == ']') {
            pos_++;
            return v;
        }
        for (;;) {
            skip_space();
            if (peek() == ']') return fail("trailing comma");
            std::optional<Value> item = value(depth);
            if (!item) return std::nullopt;
            v.push(std::move(*item));
            skip_space();
            if (peek() == ',') {
                pos_++;
                continue;
            }
            if (peek() == ']') {
                pos_++;
                return v;
            }
            return fail(peek() == '/' ? "comments are not JSON" : "expected ',' or ']'");
        }
    }

    std::optional<Value> number() {
        const bool negative = peek() == '-';
        if (negative) pos_++;
        if (at_end() || peek() < '0' || peek() > '9') return fail("expected a digit");
        if (peek() == '0' && pos_ + 1 < text_.size() && text_[pos_ + 1] >= '0' && text_[pos_ + 1] <= '9')
            return fail("numbers do not start with 0");
        const uint64_t limit = negative ? uint64_t(INT64_MAX) + 1 : uint64_t(INT64_MAX);
        uint64_t n = 0;
        while (!at_end() && peek() >= '0' && peek() <= '9') {
            const uint64_t digit = uint64_t(peek() - '0');
            if (n > (limit - digit) / 10) return fail("number out of range");
            n = n * 10 + digit;
            pos_++;
        }
        if (peek() == '.' || peek() == 'e' || peek() == 'E') return fail("number is not an integer");
        if (negative) return Value(n == uint64_t(INT64_MAX) + 1 ? INT64_MIN : -int64_t(n));
        return Value(int64_t(n));
    }

    static void append_utf8(std::string& out, uint32_t cp) {
        if (cp < 0x80) {
            out.push_back(char(cp));
        } else if (cp < 0x800) {
            out.push_back(char(0xC0 | (cp >> 6)));
            out.push_back(char(0x80 | (cp & 0x3F)));
        } else if (cp < 0x10000) {
            out.push_back(char(0xE0 | (cp >> 12)));
            out.push_back(char(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(char(0x80 | (cp & 0x3F)));
        } else {
            out.push_back(char(0xF0 | (cp >> 18)));
            out.push_back(char(0x80 | ((cp >> 12) & 0x3F)));
            out.push_back(char(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back(char(0x80 | (cp & 0x3F)));
        }
    }

    std::optional<uint32_t> hex4() {
        if (pos_ + 4 > text_.size()) return fail("incomplete \\u escape"), std::nullopt;
        uint32_t v = 0;
        for (int i = 0; i < 4; i++) {
            const char c = text_[pos_++];
            v <<= 4;
            if (c >= '0' && c <= '9') v |= uint32_t(c - '0');
            else if (c >= 'a' && c <= 'f') v |= uint32_t(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') v |= uint32_t(c - 'A' + 10);
            else return fail("bad \\u escape"), std::nullopt;
        }
        return v;
    }

    // One UTF-8 sequence starting at pos_ (well formed: no overlong forms, no surrogates, at most U+10FFFF).
    bool utf8_sequence(std::string& out) {
        const auto b = [&](size_t i) { return uint8_t(text_[i]); };
        const uint8_t c = b(pos_);
        size_t n;
        uint32_t cp, min;
        if (c >= 0xC2 && c <= 0xDF) n = 2, cp = c & 0x1F, min = 0x80;
        else if (c >= 0xE0 && c <= 0xEF) n = 3, cp = c & 0x0F, min = 0x800;
        else if (c >= 0xF0 && c <= 0xF4) n = 4, cp = c & 0x07, min = 0x10000;
        else return fail("invalid UTF-8"), false;
        if (pos_ + n > text_.size()) return fail("invalid UTF-8"), false;
        for (size_t i = 1; i < n; i++) {
            if ((b(pos_ + i) & 0xC0) != 0x80) return fail("invalid UTF-8"), false;
            cp = (cp << 6) | (b(pos_ + i) & 0x3F);
        }
        if (cp < min || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) return fail("invalid UTF-8"), false;
        out.append(text_.substr(pos_, n));
        pos_ += n;
        return true;
    }

    std::optional<std::string> string() {
        pos_++;  // '"'
        std::string out;
        for (;;) {
            if (at_end()) return fail("unterminated string");
            const uint8_t c = uint8_t(peek());
            if (c == '"') {
                pos_++;
                return out;
            }
            if (c < 0x20) return fail("control character in a string");
            if (c >= 0x80) {
                if (!utf8_sequence(out)) return std::nullopt;
                continue;
            }
            pos_++;
            if (c != '\\') {
                out.push_back(char(c));
                continue;
            }
            if (at_end()) return fail("unterminated string");
            const char e = text_[pos_++];
            switch (e) {
            case '"': out.push_back('"'); break;
            case '\\': out.push_back('\\'); break;
            case '/': out.push_back('/'); break;
            case 'b': out.push_back('\b'); break;
            case 'f': out.push_back('\f'); break;
            case 'n': out.push_back('\n'); break;
            case 'r': out.push_back('\r'); break;
            case 't': out.push_back('\t'); break;
            case 'u': {
                std::optional<uint32_t> cp = hex4();
                if (!cp) return std::nullopt;
                if (*cp >= 0xDC00 && *cp <= 0xDFFF) return fail("lone low surrogate");
                if (*cp >= 0xD800 && *cp <= 0xDBFF) {
                    if (text_.substr(pos_, 2) != "\\u") return fail("lone high surrogate");
                    pos_ += 2;
                    std::optional<uint32_t> low = hex4();
                    if (!low) return std::nullopt;
                    if (*low < 0xDC00 || *low > 0xDFFF) return fail("lone high surrogate");
                    *cp = 0x10000 + ((*cp - 0xD800) << 10) + (*low - 0xDC00);
                }
                append_utf8(out, *cp);
                break;
            }
            default: return fail("unknown escape");
            }
        }
    }

    std::string_view text_;
    size_t pos_ = 0;
    ParseError error_;
};

void write_string(std::string& out, const std::string& s) {
    static const char* hex = "0123456789abcdef";
    out.push_back('"');
    for (const char ch : s) {
        const uint8_t c = uint8_t(ch);
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\b': out += "\\b"; break;
        case '\f': out += "\\f"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (c < 0x20) {
                out += "\\u00";
                out.push_back(hex[c >> 4]);
                out.push_back(hex[c & 15]);
            } else {
                out.push_back(ch);
            }
        }
    }
    out.push_back('"');
}

void write_scalar(std::string& out, const Value& v) {
    switch (v.type()) {
    case Value::Type::Null: out += "null"; break;
    case Value::Type::Bool: out += v.as_bool() ? "true" : "false"; break;
    case Value::Type::Int: out += std::to_string(v.as_int()); break;
    case Value::Type::String: write_string(out, v.as_string()); break;
    default: break;
    }
}

void write_indented(std::string& out, const Value& v, int indent) {
    const std::string pad(size_t(indent + 2), ' ');
    if (v.type() == Value::Type::Array) {
        if (v.items().empty()) {
            out += "[]";
            return;
        }
        out += "[\n";
        for (size_t i = 0; i < v.items().size(); i++) {
            out += pad;
            write_indented(out, v.items()[i], indent + 2);
            out += i + 1 < v.items().size() ? ",\n" : "\n";
        }
        out += std::string(size_t(indent), ' ') + "]";
    } else if (v.type() == Value::Type::Object) {
        if (v.members().empty()) {
            out += "{}";
            return;
        }
        out += "{\n";
        for (size_t i = 0; i < v.members().size(); i++) {
            out += pad;
            write_string(out, v.members()[i].first);
            out += ": ";
            write_indented(out, v.members()[i].second, indent + 2);
            out += i + 1 < v.members().size() ? ",\n" : "\n";
        }
        out += std::string(size_t(indent), ' ') + "}";
    } else {
        write_scalar(out, v);
    }
}

void write_compact_sorted(std::string& out, const Value& v) {
    if (v.type() == Value::Type::Array) {
        out.push_back('[');
        for (size_t i = 0; i < v.items().size(); i++) {
            if (i) out.push_back(',');
            write_compact_sorted(out, v.items()[i]);
        }
        out.push_back(']');
    } else if (v.type() == Value::Type::Object) {
        std::vector<const std::pair<std::string, Value>*> sorted;
        for (const auto& m : v.members()) sorted.push_back(&m);
        std::sort(sorted.begin(), sorted.end(), [](const auto* a, const auto* b) { return a->first < b->first; });
        out.push_back('{');
        for (size_t i = 0; i < sorted.size(); i++) {
            if (i) out.push_back(',');
            write_string(out, sorted[i]->first);
            out.push_back(':');
            write_compact_sorted(out, sorted[i]->second);
        }
        out.push_back('}');
    } else {
        write_scalar(out, v);
    }
}

constexpr std::array<uint32_t, 256> make_crc_table() {
    std::array<uint32_t, 256> t{};
    for (uint32_t i = 0; i < 256; i++) {
        uint32_t c = i;
        for (int k = 0; k < 8; k++) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
        t[i] = c;
    }
    return t;
}

constexpr std::array<uint32_t, 256> kCrcTable = make_crc_table();

}  // namespace

std::optional<Value> parse(std::string_view text, ParseError* error) {
    return Parser(text).document(error);
}

std::string write(const Value& v) {
    std::string out;
    write_indented(out, v, 0);
    out.push_back('\n');
    return out;
}

std::string write_canonical(const Value& v) {
    std::string out;
    write_compact_sorted(out, v);
    return out;
}

uint32_t crc32(std::string_view bytes) {
    uint32_t c = 0xFFFFFFFFu;
    for (const char ch : bytes) c = kCrcTable[(c ^ uint8_t(ch)) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

}  // namespace remake::core::json
