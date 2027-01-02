#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"

#include "UTF8Text.h"
#include "Domain/Type.h"
#include <stdexcept>

namespace FlintEngine
{
    UTF8Text::UTF8Text(UTF8String bytes)
        : m_bytes(FlintStd::move(bytes))
    {
        // NOTE: Decode the whole input once to reject malformed UTF-8.
        (void)m_bytes.Length();
    }

    UTF8Text UTF8Text::operator + (const UTF8Text& other) const
    {
        return UTF8Text(m_bytes + other.m_bytes);
    }
}
