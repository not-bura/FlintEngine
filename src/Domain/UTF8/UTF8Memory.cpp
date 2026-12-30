#include "UTF8.h"

using namespace FlintEngine;

UTF8Memory::UTF8Memory(const char* source)
    : UTF8Memory(reinterpret_cast<const char8_t*>(source))
{
}

UTF8Memory::UTF8Memory(const char8_t* source)
    : UTF8Memory(source, static_cast<ui4>(UTF8StringView(source).ByteLength()))
{
}

UTF8Memory::UTF8Memory(const char* source, ui4 length)
    : UTF8Memory(reinterpret_cast<const char8_t*>(source), length)
{
}

UTF8Memory::UTF8Memory(const char8_t* source, ui4 length)
    : m_pointer(source)
    , m_length(length)
{
}

const UTF8Char UTF8Memory::operator [] (const int index) const
{
    return UTF8StringView(m_pointer, m_length)[index];
}

const UTF8Char UTF8Memory::operator [] (const ui1 index) const
{
    return UTF8StringView(m_pointer, m_length)[index];
}

const UTF8Char UTF8Memory::operator [] (const ui2 index) const
{
    return UTF8StringView(m_pointer, m_length)[index];
}

const UTF8Char UTF8Memory::operator [] (const ui4 index) const
{
    return UTF8StringView(m_pointer, m_length)[index];
}

const UTF8Char UTF8Memory::operator [] (const ui8& index) const
{
    return UTF8StringView(m_pointer, m_length)[index];
}

UTF8Memory::operator const char* () const noexcept
{
    return reinterpret_cast<const char*>(m_pointer);
}

const char8_t* UTF8Memory::begin() const noexcept
{
    return m_pointer;
}

const char8_t* UTF8Memory::end() const noexcept
{
    return m_pointer + m_length;
}
