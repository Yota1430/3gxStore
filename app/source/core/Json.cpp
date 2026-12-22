#include "core/Json.hpp"
#include "core/Text.hpp"

#include <cstdio>
#include <cstdlib>

namespace core
{
    static const Json kNull;

    const std::string &Json::str() const { return _type == Type::String ? _string : kNull._string; }
    const std::vector<Json> &Json::items() const { return _type == Type::Array ? _items : kNull._items; }
    const std::vector<std::pair<std::string, Json>> &Json::members() const { return _type == Type::Object ? _members : kNull._members; }

    const Json &Json::operator[](std::string_view key) const
    {
        for (const auto &member : members())
            if (member.first == key)
                return member.second;
        return kNull;
    }

    bool Json::toUint(uint32_t &out) const
    {
        if (_type != Type::Number || !(_number >= 0 && _number <= 4294967295.0))
            return false;
        out = static_cast<uint32_t>(_number);
        return static_cast<double>(out) == _number;
    }

    static constexpr int kMaxDepth = 16;

    bool JsonReader::fail(const char *error)
    {
        if (ok())
            _error = error;
        return false;
    }

    std::string JsonReader::error() const { return std::string(_error) + " @" + std::to_string(_pos); }

    void JsonReader::restart(size_t pos)
    {
        _pos = pos;
        _error = "";
        _tooMany = false;
    }

    void JsonReader::skipSpace()
    {
        while (_pos < _text.size() && (_text[_pos] == ' ' || _text[_pos] == '\t' || _text[_pos] == '\n' || _text[_pos] == '\r'))
            _pos++;
    }

    bool JsonReader::take(char c)
    {
        if (_pos >= _text.size() || _text[_pos] != c)
            return false;
        _pos++;
        return true;
    }

    bool JsonReader::open(char bracket)
    {
        if (_pos == 0 && _text.substr(0, 3) == "\xEF\xBB\xBF")
            _pos = 3;
        skipSpace();
        return take(bracket) || fail("bracket expected");
    }

    bool JsonReader::next(char close, bool &first)
    {
        if (!ok())
            return false;
        skipSpace();
        if (take(close))
            return false;
        if (!first && !take(','))
            return fail("',' expected");
        first = false;
        skipSpace();
        return true;
    }

    bool JsonReader::nextMember(bool &first, std::string &key)
    {
        if (!next('}', first))
            return false;
        key.clear();
        if (_pos >= _text.size() || _text[_pos] != '"')
            return fail("key expected");
        if (!string(&key))
            return false;
        skipSpace();
        return take(':') || fail("':' expected");
    }

    bool JsonReader::nextItem(bool &first) { return next(']', first); }

    bool JsonReader::read(Json &out)
    {
        out = Json();
        _nodes = 0;
        skipSpace();
        if (value(&out, 0))
            return true;
        out = Json();
        return false;
    }

    bool JsonReader::skip()
    {
        skipSpace();
        return value(nullptr, 0);
    }

    bool JsonReader::atEnd()
    {
        skipSpace();
        return ok() && (_pos == _text.size() || fail("trailing data"));
    }

    bool JsonReader::word(std::string_view text)
    {
        if (_text.substr(_pos, text.size()) != text)
            return fail("bad word");
        _pos += text.size();
        return true;
    }

    bool JsonReader::value(Json *out, int depth)
    {
        if (depth > kMaxDepth)
            return fail("too deep");
        if (out != nullptr && ++_nodes > kMaxNodes)
        {
            _tooMany = true;
            return fail("too many values");
        }
        if (_pos >= _text.size())
            return fail("unexpected end");

        Json::Type  type = Json::Type::Null;
        bool        good;
        const char  c = _text[_pos];

        if (out != nullptr)
            out->_begin = static_cast<uint32_t>(_pos);
        switch (c)
        {
            case '{': type = Json::Type::Object; good = object(out, depth); break;
            case '[': type = Json::Type::Array;  good = array(out, depth); break;
            case '"': type = Json::Type::String; good = string(out != nullptr ? &out->_string : nullptr); break;
            case 't': type = Json::Type::Bool;   good = word("true"); break;
            case 'f': type = Json::Type::Bool;   good = word("false"); break;
            case 'n': good = word("null"); break;
            default:  type = Json::Type::Number; good = number(out); break;
        }
        if (out != nullptr)
        {
            out->_type = type;
            out->_end = static_cast<uint32_t>(_pos);
            if (c == 't')
                out->_number = 1;
        }
        return good;
    }

    bool JsonReader::object(Json *out, int depth)
    {
        std::string key;

        _pos++;
        for (bool first = true; nextMember(first, key);)
        {
            skipSpace();
            if (out != nullptr)
                out->_members.emplace_back(key, Json());
            if (!value(out != nullptr ? &out->_members.back().second : nullptr, depth + 1))
                return false;
        }
        return ok();
    }

    bool JsonReader::array(Json *out, int depth)
    {
        _pos++;
        for (bool first = true; nextItem(first);)
        {
            if (out != nullptr)
                out->_items.emplace_back();
            if (!value(out != nullptr ? &out->_items.back() : nullptr, depth + 1))
                return false;
        }
        return ok();
    }

    bool JsonReader::hex4(char32_t &out)
    {
        if (_text.size() - _pos < 4)
            return false;
        out = 0;
        for (int i = 0; i < 4; i++)
        {
            const char c = _text[_pos++];

            out <<= 4;
            if (c >= '0' && c <= '9')      out |= static_cast<char32_t>(c - '0');
            else if (c >= 'a' && c <= 'f') out |= static_cast<char32_t>(c - 'a' + 10);
            else if (c >= 'A' && c <= 'F') out |= static_cast<char32_t>(c - 'A' + 10);
            else
                return false;
        }
        return true;
    }

    bool JsonReader::string(std::string *out)
    {
        const auto add = [out](std::string_view text)
        {
            if (out != nullptr)
                out->append(text);
        };

        _pos++;
        while (_pos < _text.size())
        {
            const unsigned char c = static_cast<unsigned char>(_text[_pos]);

            if (c == '"')
            {
                _pos++;
                return true;
            }
            if (c < 0x20)
                return fail("control character");
            if (c != '\\')
            {
                char32_t        ch;
                const size_t    start = _pos;

                if (!decodeUtf8(_text, _pos, ch))
                    return fail("bad utf-8");
                add(_text.substr(start, _pos - start));
                continue;
            }

            if (++_pos >= _text.size())
                break;
            switch (_text[_pos++])
            {
                case '"':  add("\""); break;
                case '\\': add("\\"); break;
                case '/':  add("/"); break;
                case 'b':  add("\b"); break;
                case 'f':  add("\f"); break;
                case 'n':  add("\n"); break;
                case 'r':  add("\r"); break;
                case 't':  add("\t"); break;
                case 'u':
                {
                    char32_t high, low;

                    if (!hex4(high))
                        return fail("bad \\u");
                    if (high >= 0xD800 && high <= 0xDBFF)
                    {
                        if (!take('\\') || !take('u') || !hex4(low) || low < 0xDC00 || low > 0xDFFF)
                            return fail("bad surrogate");
                        high = 0x10000 + ((high - 0xD800) << 10) + (low - 0xDC00);
                    }
                    else if (high >= 0xDC00 && high <= 0xDFFF)
                        return fail("bad surrogate");
                    {
                        std::string encoded;

                        appendUtf8(encoded, high);
                        add(encoded);
                    }
                    break;
                }
                default:
                    return fail("bad escape");
            }
        }
        return fail("unterminated string");
    }

    size_t JsonReader::digits()
    {
        const size_t start = _pos;

        while (_pos < _text.size() && _text[_pos] >= '0' && _text[_pos] <= '9')
            _pos++;
        return _pos - start;
    }

    bool JsonReader::number(Json *out)
    {
        const size_t start = _pos;

        take('-');
        if (take('0'))
            ;
        else if (digits() == 0)
            return fail("bad value");
        if (take('.') && digits() == 0)
            return fail("bad number");
        if (take('e') || take('E'))
        {
            if (!take('+'))
                take('-');
            if (digits() == 0)
                return fail("bad number");
        }
        if (_pos - start > 40)
            return fail("bad number");
        if (out != nullptr)
            out->_number = std::strtod(std::string(_text.substr(start, _pos - start)).c_str(), nullptr);
        return true;
    }

    bool Json::parse(std::string_view text, Json &out, std::string &error)
    {
        JsonReader reader(text, text.substr(0, 3) == "\xEF\xBB\xBF" ? 3 : 0);

        if (reader.read(out) && reader.atEnd())
            return true;
        out = Json();
        error = reader.error();
        return false;
    }

    std::string jsonQuote(std::string_view text)
    {
        std::string out = "\"";

        for (char c : text)
        {
            if (c == '"' || c == '\\')
            {
                out += '\\';
                out += c;
            }
            else if (static_cast<unsigned char>(c) < 0x20)
            {
                char buffer[8];

                std::snprintf(buffer, sizeof(buffer), "\\u%04x", static_cast<unsigned>(static_cast<unsigned char>(c)));
                out += buffer;
            }
            else
                out += c;
        }
        return out + "\"";
    }
}
