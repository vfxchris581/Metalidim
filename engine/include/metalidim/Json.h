#pragma once
// Small self-contained JSON value, parser and writer (used for projects, presets and mappings).
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace mdm {

class Json {
public:
    enum class Type { Null, Bool, Number, String, Array, Object };
    using Array = std::vector<Json>;
    using Object = std::vector<std::pair<std::string, Json>>;  // keeps key order

    Json() = default;
    Json(std::nullptr_t) {}
    Json(bool b) : type_(Type::Bool), b_(b) {}
    Json(int v) : type_(Type::Number), n_(v) {}
    Json(long v) : type_(Type::Number), n_(static_cast<double>(v)) {}
    Json(long long v) : type_(Type::Number), n_(static_cast<double>(v)) {}
    Json(unsigned v) : type_(Type::Number), n_(v) {}
    Json(unsigned long v) : type_(Type::Number), n_(static_cast<double>(v)) {}
    Json(unsigned long long v) : type_(Type::Number), n_(static_cast<double>(v)) {}
    Json(double v) : type_(Type::Number), n_(v) {}
    Json(const char* s) : type_(Type::String), s_(s) {}
    Json(std::string s) : type_(Type::String), s_(std::move(s)) {}
    Json(Array a) : type_(Type::Array), a_(std::move(a)) {}
    Json(Object o) : type_(Type::Object), o_(std::move(o)) {}
    static Json array() { return Json(Array{}); }
    static Json object() { return Json(Object{}); }

    Type type() const { return type_; }
    bool isNull() const { return type_ == Type::Null; }
    bool isObject() const { return type_ == Type::Object; }
    bool isArray() const { return type_ == Type::Array; }
    bool isNumber() const { return type_ == Type::Number; }
    bool isString() const { return type_ == Type::String; }
    bool isBool() const { return type_ == Type::Bool; }

    double number(double def = 0) const { return type_ == Type::Number ? n_ : def; }
    int integer(int def = 0) const { return type_ == Type::Number ? static_cast<int>(n_) : def; }
    bool boolean(bool def = false) const { return type_ == Type::Bool ? b_ : def; }
    const std::string& string() const { static const std::string e; return type_ == Type::String ? s_ : e; }
    std::string string(const std::string& def) const { return type_ == Type::String ? s_ : def; }
    const Array& items() const { static const Array e; return type_ == Type::Array ? a_ : e; }
    const Object& members() const { static const Object e; return type_ == Type::Object ? o_ : e; }

    // Object access. operator[] on a const object returns null for missing keys.
    const Json& operator[](const std::string& key) const;
    Json& operator[](const std::string& key);  // inserts (converts null to object)
    bool has(const std::string& key) const;
    void push(Json v);                          // array append (converts null to array)
    size_t size() const { return type_ == Type::Array ? a_.size() : (type_ == Type::Object ? o_.size() : 0); }

    std::string dump(int indent = 2) const;
    static Json parse(const std::string& text);  // throws JsonError

private:
    void dumpTo(std::string& out, int indent, int depth) const;
    Type type_ = Type::Null;
    bool b_ = false;
    double n_ = 0;
    std::string s_;
    Array a_;
    Object o_;
};

struct JsonError : std::runtime_error {
    using std::runtime_error::runtime_error;
};

}  // namespace mdm
