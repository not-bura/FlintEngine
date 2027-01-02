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
    using std::strtof;

    std::string NativeString(FlintEngine::UTF8StringView text);

    FlintEngine::UTF8String FromNativeString(const std::string& text);

    template <std::integral T> FlintEngine::UTF8String to_string(T value)
    {
        char _buffer[32];
        const auto _end = std::to_chars(_buffer, _buffer + sizeof(_buffer), value).ptr;
        return FlintEngine::UTF8String(_buffer, static_cast<::size>(_end - _buffer));
    }
    using std::to_wstring;
    using std::u8string;
    using std::wstring;
    using std::wstring_view;
}

template <> struct std::hash<FlintEngine::UTF8StringView>
{
    ::size operator () (FlintEngine::UTF8StringView text) const noexcept
    {
        return std::hash<std::string_view>{}({ text.data(), text.size() });
    }
};
