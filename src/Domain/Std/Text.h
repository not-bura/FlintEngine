#pragma once

#include "Domain/UTF8/UTF8String.h"
#include <charconv>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <string_view>

namespace FlintStd
{
    using std::from_chars;
    using std::from_chars_result;
    using std::printf;
    using std::snprintf;
    using std::stoi;
    using string = FlintEngine::UTF8String;
    using string_view = FlintEngine::UTF8StringView;
    using std::strtof;

    std::string NativeString(string_view text);

    string FromNativeString(const std::string& text);

    template <std::integral T> string to_string(T value)
    {
        char _buffer[32];
        const auto _end = std::to_chars(_buffer, _buffer + sizeof(_buffer), value).ptr;
        return string(_buffer, static_cast<::size>(_end - _buffer));
    }
    using std::to_wstring;
    using std::u8string;
    using std::wstring;
    using std::wstring_view;
}

template <> struct std::hash<FlintEngine::UTF8StringView>
{
    ::size operator()(FlintEngine::UTF8StringView text) const noexcept
    {
        return std::hash<std::string_view>{}({ text.data(), text.size() });
    }
};
