#pragma once
#include "Domain/Std/Filesystem.h"
#include "Domain/Std/Text.h"

#include "Domain/UTF8/UTF8Text.h"
#include <filesystem>

namespace FlintEngine
{
    class Path
    {
    private:
        std::filesystem::path m_value;
        explicit Path(std::filesystem::path value);

    public:
        Path() = default;
        static Path FromNative(std::filesystem::path value);
#ifdef _WIN32
        static Path FromNative(const char*) = delete;
        static Path FromNative(const UTF8String&) = delete;
#endif
        static Path FromUTF8(const UTF8Text& text);
        bool operator == (const Path&) const = default;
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
        Path Join(const UTF8Text& child) const;
        Path RelativeIfInside(const Path& root) const;
        UTF8Text Stem() const;
        UTF8Text ToUTF8() const;
        UTF8Text GenericUTF8() const;
    };
}
