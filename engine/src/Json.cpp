#include "metalidim/Json.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <locale>
#include <sstream>

namespace mdm {

const Json& Json::operator[](const std::string& key) const {
    static const Json null;
    if (type_ != Type::Object) return null;
    for (const auto& kv : o_) if (kv.first == key) return kv.second;
    return null;
}

Json& Json::operator[](const std::string& key) {
    if (type_ == Type::Null) type_ = Type::Object;
    if (type_ != Type::Object) throw JsonError("not an object");
    for (auto& kv : o_) if (kv.first == key) return kv.second;
    o_.emplace_back(key, Json());
    return o_.back().second;
}

bool Json::has(const std::string& key) const {
    if (type_ != Type::Object) return false;
    for (const auto& kv : o_) if (kv.first == key) return true;
    return false;
}

void Json::push(Json v) {
    if (type_ == Type::Null) type_ = Type::Array;
    if (type_ != Type::Array) throw JsonError("not an array");
    a_.push_back(std::move(v));
}

namespace {
void escape(std::string& out, const std::string& s) {
    out += '"';
    for (unsigned char c : s) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) { char buf[8]; std::snprintf(buf, sizeof buf, "\\u%04x", c); out += buf; }
                else out += static_cast<char>(c);
        }
    }
    out += '"';
}
}  // namespace

void Json::dumpTo(std::string& out, int indent, int depth) const {
    auto nl = [&](int d) {
        if (indent <= 0) return;
        out += '\n';
        out.append(static_cast<size_t>(d * indent), ' ');
    };
    switch (type_) {
        case Type::Null: out += "null"; break;
        case Type::Bool: out += b_ ? "true" : "false"; break;
        case Type::Number: {
            if (std::isfinite(n_) && n_ == std::floor(n_) && std::fabs(n_) < 9e15) {
                char buf[32]; std::snprintf(buf, sizeof buf, "%lld", static_cast<long long>(n_)); out += buf;
            } else if (std::isfinite(n_)) {
                // Locale-independent: always '.' as decimal separator.
                std::ostringstream os;
                os.imbue(std::locale::classic());
                os.precision(10);
                os << n_;
                out += os.str();
            } else out += "null";
            break;
        }
        case Type::String: escape(out, s_); break;
        case Type::Array: {
            if (a_.empty()) { out += "[]"; break; }
            // Short arrays of scalars stay on one line.
            bool flat = a_.size() <= 16;
            for (const auto& v : a_) if (v.type_ == Type::Array || v.type_ == Type::Object) flat = false;
            out += '[';
            for (size_t i = 0; i < a_.size(); ++i) {
                if (i) out += flat ? ", " : ",";
                if (!flat) nl(depth + 1);
                a_[i].dumpTo(out, indent, depth + 1);
            }
            if (!flat) nl(depth);
            out += ']';
            break;
        }
        case Type::Object: {
            if (o_.empty()) { out += "{}"; break; }
            out += '{';
            for (size_t i = 0; i < o_.size(); ++i) {
                if (i) out += ',';
                nl(depth + 1);
                escape(out, o_[i].first);
                out += indent > 0 ? ": " : ":";
                o_[i].second.dumpTo(out, indent, depth + 1);
            }
            nl(depth);
            out += '}';
            break;
        }
    }
}

std::string Json::dump(int indent) const {
    std::string out;
    dumpTo(out, indent, 0);
    return out;
}

namespace {
class Parser {
public:
    explicit Parser(const std::string& t) : t_(t) {}
    Json parseDocument() {
        Json v = value();
        ws();
        if (p_ != t_.size()) fail("trailing characters");
        return v;
    }

private:
    [[noreturn]] void fail(const char* msg) {
        size_t line = 1;
        for (size_t i = 0; i < p_ && i < t_.size(); ++i) if (t_[i] == '\n') ++line;
        throw JsonError(std::string("JSON parse error (line ") + std::to_string(line) + "): " + msg);
    }
    void ws() { while (p_ < t_.size() && (t_[p_] == ' ' || t_[p_] == '\n' || t_[p_] == '\r' || t_[p_] == '\t')) ++p_; }
    bool eat(char c) { ws(); if (p_ < t_.size() && t_[p_] == c) { ++p_; return true; } return false; }
    Json value() {
        if (++depth_ > 200) fail("nesting too deep");
        ws();
        if (p_ >= t_.size()) fail("unexpected end");
        Json r;
        char c = t_[p_];
        if (c == '{') r = object();
        else if (c == '[') r = array();
        else if (c == '"') r = Json(str());
        else if (t_.compare(p_, 4, "true") == 0) { p_ += 4; r = Json(true); }
        else if (t_.compare(p_, 5, "false") == 0) { p_ += 5; r = Json(false); }
        else if (t_.compare(p_, 4, "null") == 0) { p_ += 4; r = Json(); }
        else r = num();
        --depth_;
        return r;
    }
    Json object() {
        Json o = Json::object();
        ++p_;
        if (eat('}')) return o;
        do {
            ws();
            if (p_ >= t_.size() || t_[p_] != '"') fail("expected key");
            std::string k = str();
            if (!eat(':')) fail("expected ':'");
            o[k] = value();
        } while (eat(','));
        if (!eat('}')) fail("expected '}'");
        return o;
    }
    Json array() {
        Json a = Json::array();
        ++p_;
        if (eat(']')) return a;
        do { a.push(value()); } while (eat(','));
        if (!eat(']')) fail("expected ']'");
        return a;
    }
    static void utf8(std::string& o, unsigned cp) {
        if (cp < 0x80) o += static_cast<char>(cp);
        else if (cp < 0x800) { o += static_cast<char>(0xC0 | (cp >> 6)); o += static_cast<char>(0x80 | (cp & 0x3F)); }
        else if (cp < 0x10000) { o += static_cast<char>(0xE0 | (cp >> 12)); o += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); o += static_cast<char>(0x80 | (cp & 0x3F)); }
        else { o += static_cast<char>(0xF0 | (cp >> 18)); o += static_cast<char>(0x80 | ((cp >> 12) & 0x3F)); o += static_cast<char>(0x80 | ((cp >> 6) & 0x3F)); o += static_cast<char>(0x80 | (cp & 0x3F)); }
    }
    unsigned hex4() {
        if (p_ + 4 > t_.size()) fail("bad \\u escape");
        unsigned v = 0;
        for (int i = 0; i < 4; ++i) {
            char c = t_[p_++];
            v <<= 4;
            if (c >= '0' && c <= '9') v |= static_cast<unsigned>(c - '0');
            else if (c >= 'a' && c <= 'f') v |= static_cast<unsigned>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') v |= static_cast<unsigned>(c - 'A' + 10);
            else fail("bad hex digit");
        }
        return v;
    }
    std::string str() {
        std::string o;
        ++p_;
        while (true) {
            if (p_ >= t_.size()) fail("unterminated string");
            char c = t_[p_++];
            if (c == '"') break;
            if (c == '\\') {
                if (p_ >= t_.size()) fail("bad escape");
                char e = t_[p_++];
                switch (e) {
                    case '"': o += '"'; break; case '\\': o += '\\'; break; case '/': o += '/'; break;
                    case 'b': o += '\b'; break; case 'f': o += '\f'; break; case 'n': o += '\n'; break;
                    case 'r': o += '\r'; break; case 't': o += '\t'; break;
                    case 'u': {
                        unsigned cp = hex4();
                        if (cp >= 0xD800 && cp <= 0xDBFF && p_ + 6 <= t_.size() && t_[p_] == '\\' && t_[p_ + 1] == 'u') {
                            p_ += 2;
                            unsigned lo = hex4();
                            cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00);
                        }
                        utf8(o, cp);
                        break;
                    }
                    default: fail("bad escape");
                }
            } else {
                o += c;
            }
        }
        return o;
    }
    Json num() {
        size_t s = p_;
        if (p_ < t_.size() && (t_[p_] == '-' || t_[p_] == '+')) ++p_;
        while (p_ < t_.size() && (isdigit(static_cast<unsigned char>(t_[p_])) || t_[p_] == '.' || t_[p_] == 'e' || t_[p_] == 'E' || t_[p_] == '-' || t_[p_] == '+')) ++p_;
        if (s == p_) fail("unexpected character");
        std::string n = t_.substr(s, p_ - s);
        std::istringstream is(n);
        is.imbue(std::locale::classic());
        double v = 0;
        is >> v;
        if (is.fail() || is.peek() != std::char_traits<char>::eof()) fail("bad number");
        return Json(v);
    }
    const std::string& t_;
    size_t p_ = 0;
    int depth_ = 0;
};
}  // namespace

Json Json::parse(const std::string& text) { return Parser(text).parseDocument(); }

}  // namespace mdm
