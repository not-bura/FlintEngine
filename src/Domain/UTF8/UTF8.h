#pragma once

#include "Domain/UTF8/UTF8Char.h"
#include "Domain/UTF8/UTF8String.h"
#include <string>

namespace FlintEngine
{
    struct UTF8Memory
    {
    private:
        const char8_t* m_pointer;
        const ui4 m_length;

    public:
        UTF8Memory(const char* source)
            : UTF8Memory(reinterpret_cast<const char8_t*>(source))
        {
        }
        constexpr UTF8Memory(const char8_t* source)
            : UTF8Memory(source, static_cast<ui4>(std::char_traits<char8_t>::length(source)))
        {
        }
        UTF8Memory(const char* source, ui4 length)
            : UTF8Memory(reinterpret_cast<const char8_t*>(source), length)
        {
        }
        constexpr UTF8Memory(const char8_t* source, ui4 length)
            : m_pointer(source)
            , m_length(length)
        {
        }

        const UTF8Char operator [] (const int index) const
        {
            return UTF8StringView(m_pointer, m_length)[index];
        }
        const UTF8Char operator [] (const ui1 index) const
        {
            return UTF8StringView(m_pointer, m_length)[index];
        }
        const UTF8Char operator [] (const ui2 index) const
        {
            return UTF8StringView(m_pointer, m_length)[index];
        }
        const UTF8Char operator [] (const ui4 index) const
        {
            return UTF8StringView(m_pointer, m_length)[index];
        }
        const UTF8Char operator [] (const ui8& index) const
        {
            return UTF8StringView(m_pointer, m_length)[index];
        }

        operator const char* () const noexcept
        {
            return reinterpret_cast<const char*>(m_pointer);
        }

        constexpr const char8_t* begin() const noexcept
        {
            return m_pointer;
        }
        constexpr const char8_t* end() const noexcept
        {
            return m_pointer + m_length;
        }
    };
}
