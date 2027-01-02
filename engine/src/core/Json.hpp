#pragma once
#include <cctype>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

namespace hb {
namespace Json {

struct Value {
    enum Type { TNull, TBool, TNumber, TString, TArray, TObject };
    Type type = TNull;
    bool boolean = false;
    double number = 0.0;
    std::string text;
    std::vector<Value> items;
    std::vector<std::pair<std::string, Value>> members;

    bool IsNull() const { return type == TNull; }
    bool IsBool() const { return type == TBool; }
    bool IsNumber() const { return type == TNumber; }
    bool IsString() const { return type == TString; }
    bool IsArray() const { return type == TArray; }
    bool IsObject() const { return type == TObject; }

    const Value* Find(const char* key) const {
        if (type != TObject) return nullptr;
        for (const auto& kv : members)
            if (kv.first == key) return &kv.second;
        return nullptr;
    }
    const Value& At(size_t i) const { return items[i]; }
    size_t Size() const { return type == TArray ? items.size() : (type == TObject ? members.size() : 0); }
    float Float(float def = 0.0f) const { return type == TNumber ? (float)number : def; }
    int Int(int def = 0) const { return type == TNumber ? (int)number : def; }
    bool Bool(bool def = false) const { return type == TBool ? boolean : def; }
    std::string Str(const char* def = "") const { return type == TString ? text : std::string(def); }

    float FloatAt(const char* key, float def = 0.0f) const {
        const Value* v = Find(key);
        return v ? v->Float(def) : def;
    }
    int IntAt(const char* key, int def = 0) const {
        const Value* v = Find(key);
        return v ? v->Int(def) : def;
    }
    bool BoolAt(const char* key, bool def = false) const {
        const Value* v = Find(key);
        return v ? v->Bool(def) : def;
    }
    std::string StrAt(const char* key, const char* def = "") const {
        const Value* v = Find(key);
        return v ? v->Str(def) : std::string(def);
    }
    int IndexOf(const char* key) const {
        if (type != TObject) return -1;
        for (size_t i = 0; i < members.size(); ++i)
            if (members[i].first == key) return (int)i;
        return -1;
    }
};

class Parser {
public:
    Parser(const char* text, size_t len) : s_(text), n_(len) {}

    bool ParseValue(Value& out) { return ParseValue(out, 0); }
    void SkipWhitespace() { SkipWs(); }
    size_t Position() const { return pos_; }

private:
    void SkipWs() {
        while (pos_ < n_) {
            char c = s_[pos_];
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') ++pos_;
            else break;
        }
    }

    static void AppendUtf8(std::string& out, unsigned cp) {
        if (cp < 0x80) {
            out.push_back((char)cp);
        } else if (cp < 0x800) {
            out.push_back((char)(0xC0 | (cp >> 6)));
            out.push_back((char)(0x80 | (cp & 0x3F)));
        } else if (cp < 0x10000) {
            out.push_back((char)(0xE0 | (cp >> 12)));
            out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back((char)(0x80 | (cp & 0x3F)));
        } else {
            out.push_back((char)(0xF0 | (cp >> 18)));
            out.push_back((char)(0x80 | ((cp >> 12) & 0x3F)));
            out.push_back((char)(0x80 | ((cp >> 6) & 0x3F)));
            out.push_back((char)(0x80 | (cp & 0x3F)));
        }
    }

    bool ParseString(std::string& out) {
        if (pos_ >= n_ || s_[pos_] != '"') return false;
        ++pos_;
        out.clear();
        while (pos_ < n_) {
            char c = s_[pos_++];
            if (c == '"') return true;
            if (c != '\\') {
                out.push_back(c);
                continue;
            }
            if (pos_ >= n_) return false;
            char e = s_[pos_++];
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
                    if (pos_ + 4 > n_) return false;
                    unsigned cp = 0;
                    for (int i = 0; i < 4; ++i) {
                        char h = s_[pos_++];
                        cp <<= 4;
                        if (h >= '0' && h <= '9') cp |= (unsigned)(h - '0');
                        else if (h >= 'a' && h <= 'f') cp |= (unsigned)(h - 'a' + 10);
                        else if (h >= 'A' && h <= 'F') cp |= (unsigned)(h - 'A' + 10);
                        else return false;
                    }
                    AppendUtf8(out, cp);
                    break;
                }
                default: return false;
            }
        }
        return false;
    }

    bool ParseValue(Value& out, int depth) {
        if (depth > 96) return false;
        SkipWs();
        if (pos_ >= n_) return false;
        char c = s_[pos_];
        if (c == '{') {
            ++pos_;
            out = Value();
            out.type = Value::TObject;
            SkipWs();
            if (pos_ < n_ && s_[pos_] == '}') {
                ++pos_;
                return true;
            }
            while (pos_ < n_) {
                SkipWs();
                std::string key;
                if (!ParseString(key)) return false;
                SkipWs();
                if (pos_ >= n_ || s_[pos_] != ':') return false;
                ++pos_;
                Value v;
                if (!ParseValue(v, depth + 1)) return false;
                out.members.emplace_back(std::move(key), std::move(v));
                SkipWs();
                if (pos_ < n_ && s_[pos_] == ',') {
                    ++pos_;
                    continue;
                }
                if (pos_ < n_ && s_[pos_] == '}') {
                    ++pos_;
                    return true;
                }
                return false;
            }
            return false;
        }
        if (c == '[') {
            ++pos_;
            out = Value();
            out.type = Value::TArray;
            SkipWs();
            if (pos_ < n_ && s_[pos_] == ']') {
                ++pos_;
                return true;
            }
            while (pos_ < n_) {
                Value v;
                if (!ParseValue(v, depth + 1)) return false;
                out.items.push_back(std::move(v));
                SkipWs();
                if (pos_ < n_ && s_[pos_] == ',') {
                    ++pos_;
                    continue;
                }
                if (pos_ < n_ && s_[pos_] == ']') {
                    ++pos_;
                    return true;
                }
                return false;
            }
            return false;
        }
        if (c == '"') {
            out = Value();
            out.type = Value::TString;
            return ParseString(out.text);
        }
        if (c == 't' && pos_ + 4 <= n_ && std::string(s_ + pos_, 4) == "true") {
            pos_ += 4;
            out = Value();
            out.type = Value::TBool;
            out.boolean = true;
            return true;
        }
        if (c == 'f' && pos_ + 5 <= n_ && std::string(s_ + pos_, 5) == "false") {
            pos_ += 5;
            out = Value();
            out.type = Value::TBool;
            out.boolean = false;
            return true;
        }
        if (c == 'n' && pos_ + 4 <= n_ && std::string(s_ + pos_, 4) == "null") {
            pos_ += 4;
            out = Value();
            return true;
        }
        if (c == '-' || std::isdigit((unsigned char)c)) {
            char* end = nullptr;
            double v = std::strtod(s_ + pos_, &end);
            if (end == s_ + pos_) return false;
            pos_ = (size_t)(end - s_);
            out = Value();
            out.type = Value::TNumber;
            out.number = v;
            return true;
        }
        return false;
    }

    const char* s_;
    size_t n_;
    size_t pos_ = 0;
};

inline bool Parse(const char* text, size_t len, Value& out) {
    if (!text) return false;
    Parser p(text, len);
    if (!p.ParseValue(out)) return false;
    p.SkipWhitespace();
    return true;
}

} // namespace Json
} // namespace hb
