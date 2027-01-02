#include "Streams.h"

namespace FlintEngine
{
    std::ostream& operator << (std::ostream& output, UTF8Char value)
    {
        char _bytes[4]{};
        const auto _width = value.Encode(_bytes);
        return output.write(_bytes, _width);
    }

    std::ostream& operator << (std::ostream& output, UTF8StringView value)
    {
        return output << std::string_view(value.data(), value.size());
    }

    std::istream& operator >> (std::istream& input, UTF8String& value)
    {
        std::string _token;
        if (input >> _token)
        {
            value = FlintStd::FromNativeString(_token);
        }
        return input;
    }

}

namespace FlintStd
{
    istream& getline(istream& input, FlintEngine::UTF8String& value)
    {
        std::string _line;
        std::getline(input, _line);
        value = FromNativeString(_line);
        return input;
    }

    QuotedString quoted(FlintEngine::UTF8String& value)
    {
        return { value };
    }

    ostream& operator << (ostream& output, QuotedString field)
    {
        return output << quoted(field.value.View());
    }

    istream& operator >> (istream& input, QuotedString field)
    {
        std::string _token;
        if (input >> std::quoted(_token))
        {
            field.value = FromNativeString(_token);
        }
        return input;
    }
}
