#include "UTF8.h"
#include <cstring>

using namespace FlintEngine;

UTF8String::UTF8String(const char* source)
    : m_pointer(reinterpret_cast<const char8_t*>(source))
    , m_length(static_cast<ui4>(std::strlen(source)))
{
}

UTF8String::UTF8String(const char8_t* source)
    : m_pointer(source)
    , m_length(static_cast<ui4>(std::strlen(reinterpret_cast<const char*>(source))))
{
}

UTF8String::UTF8String(const char* source, ui4 length)
    : m_pointer(reinterpret_cast<const char8_t*>(source))
    , m_length(length)
{
}

UTF8String::UTF8String(const char8_t* source, ui4 length)
    : m_pointer(source)
    , m_length(length)
{
}

const UTF8Char UTF8String::operator [] (const int index) const
{
    return UTF8Char{ m_pointer + index };
}

const UTF8Char UTF8String::operator [] (const ui1 index) const
{
    return UTF8Char{ m_pointer + index };
}

const UTF8Char UTF8String::operator [] (const ui2 index) const
{
    return UTF8Char{ m_pointer + index };
}

const UTF8Char UTF8String::operator [] (const ui4 index) const
{
    return UTF8Char{ m_pointer + index };
}

const UTF8Char UTF8String::operator [] (const ui8& index) const
{
    return UTF8Char{ m_pointer + index };
}

UTF8String::operator const char*() const noexcept
{
    return reinterpret_cast<const char*>(m_pointer);
}
