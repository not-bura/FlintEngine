#pragma once
#include <string>
#include <string_view>
#include <utility>

namespace FlintEngine
{
    // NOTE: Owns UTF-8 bytes. Borrowed views cannot outlive the owner.
    class UTF8Text
    {
    private:
        std::string m_bytes;

    public:
        UTF8Text() = default;
        explicit UTF8Text(std::string bytes);
        auto operator<=>(const UTF8Text&) const = default;
        bool operator==(const UTF8Text&) const = default;

        bool operator==(std::string_view text) const noexcept
        {
            return View() == text;
        }

        bool Empty() const noexcept
        {
            return m_bytes.empty();
        }

        std::string_view View() const& noexcept
        {
            return m_bytes;
        }

        std::string_view View() const&& = delete;

        UTF8Text operator+(const UTF8Text& other) const
        {
            return UTF8Text(m_bytes + other.m_bytes);
        }
    };
}
