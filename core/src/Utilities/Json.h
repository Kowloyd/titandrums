// Minimal JSON reader/writer for presets. Control thread only (allocates).
#pragma once

#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace titan
{
class Json
{
public:
    enum class Type { Null, Bool, Number, String, Array, Object };

    Json() = default;
    Json (bool b)               : kind (Type::Bool), number (b ? 1.0 : 0.0) {}
    Json (double n)             : kind (Type::Number), number (n) {}
    Json (int n)                : kind (Type::Number), number (n) {}
    Json (std::string s)        : kind (Type::String), text (std::move (s)) {}
    Json (const char* s)        : kind (Type::String), text (s) {}
    static Json array()         { Json j; j.kind = Type::Array; return j; }
    static Json object()        { Json j; j.kind = Type::Object; return j; }

    Type type() const           { return kind; }
    bool isObject() const       { return kind == Type::Object; }
    bool isArray() const        { return kind == Type::Array; }
    bool isNumber() const       { return kind == Type::Number || kind == Type::Bool; }

    double asNumber (double fallback = 0.0) const { return isNumber() ? number : fallback; }
    int    asInt (int fallback = 0) const;        // saturating, never undefined for huge numbers
    bool   asBool (bool fallback = false) const   { return isNumber() ? number != 0.0 : fallback; }
    std::string asString (std::string fallback = {}) const { return kind == Type::String ? text : fallback; }

    const std::vector<Json>& items() const            { return elements; }
    const std::map<std::string, Json>& members() const { return fields; }
    std::map<std::string, Json>& members()             { return fields; }
    void push (Json value)                             { elements.push_back (std::move (value)); }
    Json& operator[] (const std::string& key)          { return fields[key]; }
    const Json& at (const std::string& key) const;     // a null value when missing
    bool has (const std::string& key) const            { return fields.count (key) != 0; }

    std::string dump() const;
    static bool parse (std::string_view text, Json& result, std::string& error);

private:
    void write (std::string& out, int indent) const;
    Type kind = Type::Null;
    double number = 0.0;
    std::string text;
    std::vector<Json> elements;
    std::map<std::string, Json> fields;
};
} // namespace titan
