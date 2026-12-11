#pragma once

#include <cctype>
#include <cstdlib>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <variant>
#include <vector>

namespace mini_json {

struct Value;
using Object = std::unordered_map<std::string, Value>;
using Array = std::vector<Value>;

struct Value {
    std::variant<std::nullptr_t, bool, double, std::string, Array, Object> data = nullptr;

    bool is_object() const { return std::holds_alternative<Object>(data); }
    bool is_array() const { return std::holds_alternative<Array>(data); }
    bool is_string() const { return std::holds_alternative<std::string>(data); }
    bool is_number() const { return std::holds_alternative<double>(data); }

    const Object& as_object() const { return std::get<Object>(data); }
    const Array& as_array() const { return std::get<Array>(data); }
    const std::string& as_string() const { return std::get<std::string>(data); }
    double as_number() const { return std::get<double>(data); }
    float as_float() const { return static_cast<float>(std::get<double>(data)); }
    int as_int() const { return static_cast<int>(std::get<double>(data)); }

    bool contains(const std::string& key) const {
        if (!is_object()) return false;
        return as_object().find(key) != as_object().end();
    }

    const Value& at(const std::string& key) const {
        return as_object().at(key);
    }
};

class Parser {
public:
    explicit Parser(const std::string& src) : s_(src), pos_(0) {}

    Value parse() {
        skip_ws();
        Value v = parse_value();
        skip_ws();
        return v;
    }

private:
    const std::string& s_;
    size_t pos_;

    void skip_ws() {
        while (pos_ < s_.size() && std::isspace(static_cast<unsigned char>(s_[pos_]))) {
            ++pos_;
        }
    }

    char peek() const { return pos_ < s_.size() ? s_[pos_] : '\0'; }
    char get() { return pos_ < s_.size() ? s_[pos_++] : '\0'; }

    Value parse_value() {
        skip_ws();
        char c = peek();
        if (c == '{') return parse_object();
        if (c == '[') return parse_array();
        if (c == '"') return Value{parse_string()};
        if (c == 't') { pos_ += 4; return Value{true}; }
        if (c == 'f') { pos_ += 5; return Value{false}; }
        if (c == 'n') { pos_ += 4; return Value{nullptr}; }
        if (c == '-' || std::isdigit(static_cast<unsigned char>(c))) return parse_number();
        throw std::runtime_error("Unexpected character in JSON");
    }

    Value parse_object() {
        get(); // '{'
        Object obj;
        skip_ws();
        if (peek() == '}') { get(); return Value{std::move(obj)}; }
        while (pos_ < s_.size()) {
            skip_ws();
            std::string key = parse_string();
            skip_ws();
            if (get() != ':') throw std::runtime_error("Expected ':' in JSON object");
            Value val = parse_value();
            obj.emplace(std::move(key), std::move(val));
            skip_ws();
            char next = get();
            if (next == '}') break;
            if (next != ',') throw std::runtime_error("Expected ',' or '}' in JSON object");
        }
        return Value{std::move(obj)};
    }

    Value parse_array() {
        get(); // '['
        Array arr;
        skip_ws();
        if (peek() == ']') { get(); return Value{std::move(arr)}; }
        while (pos_ < s_.size()) {
            arr.push_back(parse_value());
            skip_ws();
            char next = get();
            if (next == ']') break;
            if (next != ',') throw std::runtime_error("Expected ',' or ']' in JSON array");
        }
        return Value{std::move(arr)};
    }

    std::string parse_string() {
        if (get() != '"') throw std::runtime_error("Expected '\"'");
        std::string out;
        while (pos_ < s_.size()) {
            char c = get();
            if (c == '"') return out;
            if (c == '\\' && pos_ < s_.size()) {
                char e = get();
                switch (e) {
                    case '"': out.push_back('"'); break;
                    case '\\': out.push_back('\\'); break;
                    case '/': out.push_back('/'); break;
                    case 'n': out.push_back('\n'); break;
                    case 'r': out.push_back('\r'); break;
                    case 't': out.push_back('\t'); break;
                    case 'u': {
                        if (pos_ + 4 <= s_.size()) {
                            unsigned int cp = 0;
                            bool okHex = true;
                            for (int hi = 0; hi < 4; ++hi) {
                                char hc = s_[pos_ + hi];
                                cp <<= 4;
                                if (hc >= '0' && hc <= '9') cp |= static_cast<unsigned int>(hc - '0');
                                else if (hc >= 'a' && hc <= 'f') cp |= static_cast<unsigned int>(10 + hc - 'a');
                                else if (hc >= 'A' && hc <= 'F') cp |= static_cast<unsigned int>(10 + hc - 'A');
                                else { okHex = false; break; }
                            }
                            pos_ += 4;
                            if (okHex) {
                                if (cp < 0x80u) {
                                    out.push_back(static_cast<char>(cp));
                                } else if (cp < 0x800u) {
                                    out.push_back(static_cast<char>(0xC0u | (cp >> 6)));
                                    out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
                                } else {
                                    out.push_back(static_cast<char>(0xE0u | (cp >> 12)));
                                    out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
                                    out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
                                }
                            } else {
                                out.push_back('?');
                            }
                        } else {
                            out.push_back('?');
                        }
                        break;
                    }
                    default: out.push_back(e); break;
                }
            } else {
                out.push_back(c);
            }
        }
        throw std::runtime_error("Unterminated JSON string");
    }

    Value parse_number() {
        const char* start = s_.c_str() + pos_;
        char* end = nullptr;
        double d = std::strtod(start, &end);
        pos_ = static_cast<size_t>(end - s_.c_str());
        return Value{d};
    }
};

inline Value parse(const std::string& src) {
    return Parser(src).parse();
}

} // namespace mini_json
