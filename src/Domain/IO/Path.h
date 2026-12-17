#pragma once
#include "Domain/UTF8/Utf8Text.h"
#include <filesystem>

namespace FlintEngine
{
    class Path
    {
        std::filesystem::path m_value;
        explicit Path(std::filesystem::path value);

    public:
        Path() = default;
        static Path FromNative(std::filesystem::path value);
#ifdef _WIN32
        static Path FromNative(const char*) = delete;
        static Path FromNative(const std::string&) = delete;
#endif
        static Path FromUtf8(const Utf8Text& text);
        bool operator==(const Path&) const = default;
        bool Empty() const noexcept
        {
            return m_value.empty();
        }

        const std::filesystem::path& Native() const& noexcept
        {
            return m_value;
        }
        const std::filesystem::path& Native() const&& = delete;

        Path Parent() const;
        Path Join(const Utf8Text& child) const;
        Path RelativeIfInside(const Path& root) const;
        Utf8Text Stem() const;
        Utf8Text ToUtf8() const;
        Utf8Text GenericUtf8() const;
    };
}
