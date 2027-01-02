#pragma once
#include "Domain/UTF8/UTF8String.h"

namespace FlintEngine
{
    // NOTE: Owns UTF-8 bytes. Borrowed views cannot outlive the owner.
    class UTF8Text
    {
    private:
        UTF8String m_bytes;

    public:
        constexpr UTF8Text() = default;
        explicit UTF8Text(UTF8String bytes);
        auto operator <=> (const UTF8Text&) const = default;
        bool operator == (const UTF8Text&) const = default;

        bool operator == (UTF8StringView text) const noexcept
        {
            return View() == text;
        }

        constexpr bool Empty() const noexcept
        {
            return m_bytes.empty();
        }

        UTF8StringView View() const& noexcept
        {
            return m_bytes;
        }

        UTF8StringView View() const&& = delete;

        UTF8Text operator + (const UTF8Text& other) const;
    };
}
