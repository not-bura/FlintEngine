#pragma once

#include "Domain/Std/Text.h"
#include <format>

template <> struct std::formatter<FlintEngine::UTF8StringView> : std::formatter<std::string_view>
{
    auto format(FlintEngine::UTF8StringView text, std::format_context& context) const
    {
        return std::formatter<std::string_view>::format({ text.data(), text.size() }, context);
    }
};

template <> struct std::formatter<FlintEngine::UTF8String> : std::formatter<FlintEngine::UTF8StringView>
{
};

template <> struct std::formatter<FlintEngine::UTF8Char> : std::formatter<FlintEngine::UTF8StringView>
{
    auto format(FlintEngine::UTF8Char value, std::format_context& context) const
    {
        char _bytes[4]{};
        return std::formatter<FlintEngine::UTF8StringView>::format({ _bytes, value.Encode(_bytes) }, context);
    }
};

namespace FlintStd
{
    template <class... Args> FlintEngine::UTF8String format(std::format_string<Args...> pattern, Args&&... args)
    {
        return FromNativeString(std::format(pattern, std::forward<Args>(args)...));
    }
}
