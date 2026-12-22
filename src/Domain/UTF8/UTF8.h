#pragma once

#include "Domain/UTF8/UTF8Char.h"
#include "Domain/UTF8/UTF8String.h"

namespace FlintEngine
{
    struct UTF8FixedChar
    {
    private:
        ui4 m_value;
    };

    struct UTF8Memory
    {
    private:
        const char8_t* m_pointer;
        const ui4 m_length;

    public:
        UTF8Memory(const char* source);
        UTF8Memory(const char8_t* source);
        UTF8Memory(const char* source, ui4 length);
        UTF8Memory(const char8_t* source, ui4 length);

        const UTF8Char operator [] (const int index) const;
        const UTF8Char operator [] (const ui1 index) const;
        const UTF8Char operator [] (const ui2 index) const;
        const UTF8Char operator [] (const ui4 index) const;
        const UTF8Char operator [] (const ui8& index) const;

        operator const char* () const noexcept;

        //char8_t* begin() noexcept;
        //char8_t* end() noexcept;
        const char8_t* begin() const noexcept;
        const char8_t* end() const noexcept;
    };
}
