#pragma once

#include "Domain/Type.h"
#include <compare>
#include <stdexcept>

namespace FlintEngine
{
    using UTF8Byte = char8_t;

    class UTF8Char
    {
        char32_t m_value;

    public:
        constexpr UTF8Char(char32_t value = 0);
        constexpr UTF8Char& operator = (const UTF8Char&) & = default;
        constexpr auto operator <=> (const UTF8Char&) const noexcept = default;

        constexpr char32_t Value() const noexcept
        {
            return m_value;
        }

        constexpr ui1 GetSize() const noexcept;
        constexpr ui1 Encode(char (&buffer)[4]) const noexcept;
        static constexpr UTF8Char Decode(const char* data, ::size remaining);
    };
}

#include "UTF8Char.hpp"
