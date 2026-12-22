#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace core
{
    class Json
    {
    public:
        enum class Type { Null, Bool, Number, String, Array, Object };

        static bool     parse(std::string_view text, Json &out, std::string &error);

        Type            type() const { return _type; }
        bool            isObject() const { return _type == Type::Object; }
        bool            isArray() const { return _type == Type::Array; }

        const std::string                               &str() const;
        const std::vector<Json>                         &items() const;
        const std::vector<std::pair<std::string, Json>> &members() const;
        bool            boolean() const { return _type == Type::Bool && _number != 0; }
        bool            toUint(uint32_t &out) const;

        uint32_t        begin() const { return _begin; }
        uint32_t        end() const { return _end; }

        const Json      &operator[](std::string_view key) const;

    private:
        friend class JsonReader;

        Type                                        _type = Type::Null;
        uint32_t                                    _begin = 0, _end = 0;
        double                                      _number = 0;
        std::string                                 _string;
        std::vector<Json>                           _items;
        std::vector<std::pair<std::string, Json>>   _members;
    };

    class JsonReader
    {
    public:
        static constexpr size_t kMaxNodes = 40000;

        explicit JsonReader(std::string_view text, size_t pos = 0): _text(text), _pos(pos) {}

        bool        open(char bracket);
        bool        nextMember(bool &first, std::string &key);
        bool        nextItem(bool &first);
        bool        read(Json &out);
        bool        skip();
        bool        atEnd();

        bool        ok() const { return _error[0] == '\0'; }
        bool        tooMany() const { return _tooMany; }
        size_t      pos() const { return _pos; }
        void        restart(size_t pos);
        std::string error() const;

    private:
        bool        fail(const char *error);
        void        skipSpace();
        bool        take(char c);
        bool        next(char close, bool &first);
        bool        word(std::string_view text);
        bool        value(Json *out, int depth);
        bool        object(Json *out, int depth);
        bool        array(Json *out, int depth);
        bool        string(std::string *out);
        bool        number(Json *out);
        bool        hex4(char32_t &out);
        size_t      digits();

        std::string_view    _text;
        size_t              _pos;
        size_t              _nodes = 0;
        bool                _tooMany = false;
        const char          *_error = "";
    };

    std::string jsonQuote(std::string_view text);
}
