#pragma once
#include <string>
#include <string_view>
#include <utility>

namespace FlintEngine
{
    // NOTE: Owns UTF-8 bytes. Borrowed views cannot outlive the owner.
    class Utf8Text
    {
        std::string m_bytes;

    public:
        Utf8Text() = default;
        explicit Utf8Text(std::string bytes);
        auto operator<=>(const Utf8Text&) const = default;
        bool operator==(const Utf8Text&) const = default;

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

        Utf8Text operator+(const Utf8Text& other) const
        {
            return Utf8Text(m_bytes + other.m_bytes);
        }
    };
}
