#pragma once
#include <map>
#include <vector>
#include <string>
#include <stdexcept>
#include <cstdlib>
#include <cmath>
#include <cctype>

namespace tutorial
{
    // Small strict JSON reader for the local manifest. No network or executable configuration.
    struct ManifestJson
    {
        enum class Type
        {
            Null,
            Object,
            Array,
            String,
            Number,
            Boolean
        } type = Type::Null;
        std::map<std::string, ManifestJson> object;
        std::vector<ManifestJson> array;
        std::string text;
        double number = 0;
        bool boolean = false;

        const ManifestJson& At(const std::string& key) const
        {
            auto found = object.find(key);
            if (type != Type::Object || found == object.end())
            {
                throw std::runtime_error("manifest field: " + key);
            }
            return found->second;
        }

        bool Has(const std::string& key) const
        {
            return object.count(key) != 0;
        }

        std::string String() const
        {
            if (type != Type::String)
            {
                throw std::runtime_error("manifest string expected");
            }
            return text;
        }

        float Number() const
        {
            if (type != Type::Number || !std::isfinite(number))
            {
                throw std::runtime_error("manifest number expected");
            }
            return float(number);
        }

        static ManifestJson Parse(const std::string& source)
        {
            struct Reader
            {
                const std::string& s;
                size_t at = 0;

                void Space()
                {
                    while (at < s.size() && std::isspace(static_cast<unsigned char>(s[at])))
                    {
                        ++at;
                    }
                }

                char Take()
                {
                    if (at >= s.size())
                    {
                        throw std::runtime_error("JSON truncated");
                    }
                    return s[at++];
                }

                void Expect(char c)
                {
                    Space();
                    if (Take() != c)
                    {
                        throw std::runtime_error("JSON punctuation");
                    }
                }

                std::string String()
                {
                    Expect('"');
                    std::string result;
                    while (true)
                    {
                        unsigned char c = Take();
                        if (c == '"')
                        {
                            return result;
                        }
                        if (c < 32)
                        {
                            throw std::runtime_error("JSON control character");
                        }
                        if (c != '\\')
                        {
                            result += char(c);
                            continue;
                        }
                        c = Take();
                        if (c == '"' || c == '\\' || c == '/')
                        {
                            result += char(c);
                        }
                        else if (c == 'n')
                        {
                            result += '\n';
                        }
                        else if (c == 'r')
                        {
                            result += '\r';
                        }
                        else if (c == 't')
                        {
                            result += '\t';
                        }
                        else if (c == 'b')
                        {
                            result += '\b';
                        }
                        else if (c == 'f')
                        {
                            result += '\f';
                        }
                        else if (c == 'u')
                        {
                            unsigned value = 0;
                            for (int i = 0; i < 4; ++i)
                            {
                                char digit = Take();
                                unsigned n = digit >= '0' && digit <= '9'   ? digit - '0'
                                             : digit >= 'a' && digit <= 'f' ? digit - 'a' + 10
                                             : digit >= 'A' && digit <= 'F' ? digit - 'A' + 10
                                                                            : 16;
                                if (n == 16)
                                {
                                    throw std::runtime_error("JSON unicode escape");
                                }
                                value = value * 16 + n;
                            }
                            if (value >= 0xd800 && value <= 0xdfff)
                            {
                                throw std::runtime_error("JSON surrogate unsupported in manifest");
                            }
                            if (value < 128)
                            {
                                result += char(value);
                            }
                            else if (value < 2048)
                            {
                                result += char(0xc0 | (value >> 6));
                                result += char(0x80 | (value & 63));
                            }
                            else
                            {
                                result += char(0xe0 | (value >> 12));
                                result += char(0x80 | ((value >> 6) & 63));
                                result += char(0x80 | (value & 63));
                            }
                        }
                        else
                        {
                            throw std::runtime_error("JSON escape");
                        }
                    }
                }

                ManifestJson Value(int depth = 0)
                {
                    if (depth > 32)
                    {
                        throw std::runtime_error("JSON nesting limit");
                    }
                    Space();
                    if (at >= s.size())
                    {
                        throw std::runtime_error("JSON empty value");
                    }
                    ManifestJson value;
                    char c = s[at];
                    if (c == '{' || c == '[')
                    {
                        ++at;
                        value.type = c == '{' ? Type::Object : Type::Array;
                        char end = c == '{' ? '}' : ']';
                        Space();
                        if (at < s.size() && s[at] == end)
                        {
                            ++at;
                            return value;
                        }
                        while (true)
                        {
                            if (c == '{')
                            {
                                std::string key = String();
                                Expect(':');
                                if (!value.object.emplace(key, Value(depth + 1)).second)
                                {
                                    throw std::runtime_error("JSON duplicate key");
                                }
                            }
                            else
                            {
                                value.array.push_back(Value(depth + 1));
                            }
                            Space();
                            char separator = Take();
                            if (separator == end)
                            {
                                return value;
                            }
                            if (separator != ',')
                            {
                                throw std::runtime_error("JSON separator");
                            }
                        }
                    }
                    if (c == '"')
                    {
                        value.type = Type::String;
                        value.text = String();
                        return value;
                    }
                    for (const char* literal : {"true", "false", "null"})
                    {
                        std::string word = literal;
                        if (s.compare(at, word.size(), word) == 0)
                        {
                            at += word.size();
                            value.type = word == "null" ? Type::Null : Type::Boolean;
                            value.boolean = word == "true";
                            return value;
                        }
                    }
                    size_t start = at;
                    if (s[at] == '-')
                    {
                        ++at;
                    }
                    if (at >= s.size())
                    {
                        throw std::runtime_error("JSON number");
                    }
                    if (s[at] == '0')
                    {
                        ++at;
                    }
                    else
                    {
                        if (s[at] < '1' || s[at] > '9')
                        {
                            throw std::runtime_error("JSON number");
                        }
                        while (at < s.size() && std::isdigit(static_cast<unsigned char>(s[at])))
                        {
                            ++at;
                        }
                    }
                    for (char marker : {'.', 'e'})
                    {
                        if (at < s.size() && (s[at] == marker || (marker == 'e' && s[at] == 'E')))
                        {
                            ++at;
                            if (marker == 'e' && at < s.size() && (s[at] == '+' || s[at] == '-'))
                            {
                                ++at;
                            }
                            size_t digits = at;
                            while (at < s.size() && std::isdigit(static_cast<unsigned char>(s[at])))
                            {
                                ++at;
                            }
                            if (at == digits)
                            {
                                throw std::runtime_error("JSON number digits");
                            }
                        }
                    }
                    value.type = Type::Number;
                    value.number = std::strtod(s.substr(start, at - start).c_str(), nullptr);
                    if (!std::isfinite(value.number))
                    {
                        throw std::runtime_error("JSON finite number");
                    }
                    return value;
                }
            } reader{source};

            auto result = reader.Value();
            reader.Space();
            if (reader.at != source.size())
            {
                throw std::runtime_error("JSON trailing data");
            }
            return result;
        }
    };
} // namespace tutorial
