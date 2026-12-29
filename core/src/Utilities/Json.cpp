#include "Utilities/Json.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <locale>
#include <sstream>

namespace titan
{
namespace
{
const Json nullValue;
constexpr int kMaxDepth = 64;

void writeString (std::string& out, const std::string& s)
{
    out += '"';
    for (const char c : s)
    {
        switch (c)
        {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n";  break;
            case '\r': out += "\\r";  break;
            case '\t': out += "\\t";  break;
            default:
                if (static_cast<unsigned char> (c) < 0x20)
                {
                    const char* hex = "0123456789abcdef";
                    out += "\\u00";
                    out += hex[(c >> 4) & 15];
                    out += hex[c & 15];
                }
                else
                    out += c;
        }
    }
    out += '"';
}

// Locale independent on every standard library, including those without floating point from_chars.
std::string formatNumber (double value)
{
    if (! std::isfinite (value))
        return "0";
    std::ostringstream stream;
    stream.imbue (std::locale::classic());
    stream.precision (15);
    stream << value;
    return stream.str();
}

class Parser
{
public:
    explicit Parser (std::string_view t) : input (t) {}

    bool run (Json& result, std::string& error)
    {
        const bool ok = value (result, 0) && (skip(), pos == input.size() || fail ("unexpected trailing data"));
        if (! ok)
            error = message + " at byte " + std::to_string (pos);
        return ok;
    }

private:
    bool fail (const char* m) { if (message.empty()) message = m; return false; }
    void skip() { while (pos < input.size() && (input[pos] == ' ' || input[pos] == '\n' || input[pos] == '\r' || input[pos] == '\t')) ++pos; }
    bool take (char c) { skip(); if (pos < input.size() && input[pos] == c) { ++pos; return true; } return false; }

    bool literal (std::string_view word, Json v, Json& out)
    {
        if (input.substr (pos, word.size()) != word) return fail ("unknown token");
        pos += word.size();
        out = std::move (v);
        return true;
    }

    bool value (Json& out, int depth)
    {
        if (depth > kMaxDepth) return fail ("nested too deeply");
        skip();
        if (pos >= input.size()) return fail ("unexpected end");
        switch (input[pos])
        {
            case '{': return object (out, depth);
            case '[': return array (out, depth);
            case '"': { std::string s; if (! string (s)) return false; out = Json (std::move (s)); return true; }
            case 't': return literal ("true", Json (true), out);
            case 'f': return literal ("false", Json (false), out);
            case 'n': return literal ("null", Json(), out);
            default:  return number (out);
        }
    }

    bool object (Json& out, int depth)
    {
        ++pos;
        out = Json::object();
        if (take ('}')) return true;
        do
        {
            skip();
            std::string key;
            if (pos >= input.size() || input[pos] != '"') return fail ("expected a key");
            if (! string (key)) return false;
            if (! take (':')) return fail ("expected ':'");
            if (! value (out[key], depth + 1)) return false;
        } while (take (','));
        return take ('}') || fail ("expected '}'");
    }

    bool array (Json& out, int depth)
    {
        ++pos;
        out = Json::array();
        if (take (']')) return true;
        do
        {
            Json element;
            if (! value (element, depth + 1)) return false;
            out.push (std::move (element));
        } while (take (','));
        return take (']') || fail ("expected ']'");
    }

    bool number (Json& out)
    {
        const auto start = pos;
        while (pos < input.size() && (std::isdigit (static_cast<unsigned char> (input[pos])) || std::string_view ("+-.eE").find (input[pos]) != std::string_view::npos))
            ++pos;
        if (start == pos) return fail ("unexpected character");
        std::istringstream stream (std::string (input.substr (start, pos - start)));
        stream.imbue (std::locale::classic());
        double v = 0.0;
        stream >> v;
        if (stream.fail() || ! stream.eof() || ! std::isfinite (v)) return fail ("malformed number");
        out = Json (v);
        return true;
    }

    bool string (std::string& out)
    {
        ++pos;
        while (pos < input.size())
        {
            const char c = input[pos++];
            if (c == '"') return true;
            if (c != '\\') { out += c; continue; }
            if (pos >= input.size()) break;
            switch (input[pos++])
            {
                case '"': out += '"'; break;   case '\\': out += '\\'; break;  case '/': out += '/'; break;
                case 'n': out += '\n'; break;  case 't': out += '\t'; break;   case 'r': out += '\r'; break;
                case 'b': out += '\b'; break;  case 'f': out += '\f'; break;
                case 'u': if (! unicode (out)) return false; break;
                default:  return fail ("unknown escape");
            }
        }
        return fail ("unterminated string");
    }

    bool hex4 (unsigned& code)
    {
        if (pos + 4 > input.size()) return fail ("bad unicode escape");
        const auto* begin = input.data() + pos;
        const auto parsed = std::from_chars (begin, begin + 4, code, 16);
        if (parsed.ptr != begin + 4) return fail ("bad unicode escape");
        pos += 4;
        return true;
    }

    bool unicode (std::string& out)
    {
        unsigned code = 0;
        if (! hex4 (code)) return false;
        if (code >= 0xDC00 && code < 0xE000) return fail ("bad surrogate pair");
        if (code >= 0xD800 && code < 0xDC00)
        {
            if (input.substr (pos, 2) != "\\u") return fail ("bad surrogate pair");
            pos += 2;
            unsigned low = 0;
            if (! hex4 (low)) return false;
            if (low < 0xDC00 || low > 0xDFFF) return fail ("bad surrogate pair");
            code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
        }
        if (code < 0x80) out += static_cast<char> (code);
        else if (code < 0x800) { out += static_cast<char> (0xC0 | (code >> 6)); out += static_cast<char> (0x80 | (code & 63)); }
        else if (code < 0x10000) { out += static_cast<char> (0xE0 | (code >> 12)); out += static_cast<char> (0x80 | ((code >> 6) & 63)); out += static_cast<char> (0x80 | (code & 63)); }
        else { out += static_cast<char> (0xF0 | (code >> 18)); out += static_cast<char> (0x80 | ((code >> 12) & 63)); out += static_cast<char> (0x80 | ((code >> 6) & 63)); out += static_cast<char> (0x80 | (code & 63)); }
        return true;
    }

    std::string_view input;
    std::size_t pos = 0;
    std::string message;
};
} // namespace

int Json::asInt (int fallback) const
{
    return isNumber() ? static_cast<int> (std::clamp (number, -1.0e9, 1.0e9)) : fallback;
}

const Json& Json::at (const std::string& key) const
{
    const auto it = fields.find (key);
    return it == fields.end() ? nullValue : it->second;
}

void Json::write (std::string& out, int indent) const
{
    const auto newline = [&out] (int depth) { out += '\n'; out.append (static_cast<std::size_t> (depth), ' '); };
    switch (kind)
    {
        case Type::Null:   out += "null"; break;
        case Type::Bool:   out += number != 0.0 ? "true" : "false"; break;
        case Type::Number: out += formatNumber (number); break;
        case Type::String: writeString (out, text); break;
        case Type::Array:
            out += '[';
            for (std::size_t i = 0; i < elements.size(); ++i)
            {
                if (i) out += ',';
                elements[i].write (out, indent + 1);
            }
            out += ']';
            break;
        case Type::Object:
        {
            out += '{';
            bool first = true;
            for (const auto& [key, child] : fields)
            {
                if (! first) out += ',';
                first = false;
                if (indent < 3) newline (indent + 1);
                writeString (out, key);
                out += ':';
                child.write (out, indent + 1);
            }
            if (! first && indent < 3) newline (indent);
            out += '}';
            break;
        }
    }
}

std::string Json::dump() const { std::string out; write (out, 0); return out; }

bool Json::parse (std::string_view text, Json& result, std::string& error) { return Parser (text).run (result, error); }
} // namespace titan
