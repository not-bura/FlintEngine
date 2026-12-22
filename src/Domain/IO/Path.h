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
        FlintStd::filesystem::path m_value;
        explicit Path(FlintStd::filesystem::path value);

    public:
        Path() = default;
        static Path FromNative(FlintStd::filesystem::path value);
#ifdef _WIN32
        static Path FromNative(const char*) = delete;
        static Path FromNative(const FlintStd::string&) = delete;
#endif
        static Path FromUTF8(const UTF8Text& text);
        bool operator==(const Path&) const = default;
        bool Empty() const noexcept
        {
            return m_value.empty();
        }

        const FlintStd::filesystem::path& Native() const& noexcept
        {
            return m_value;
        }
        const FlintStd::filesystem::path& Native() const&& = delete;

        Path Parent() const;
        Path Join(const UTF8Text& child) const;
        Path RelativeIfInside(const Path& root) const;
        UTF8Text Stem() const;
        UTF8Text ToUTF8() const;
        UTF8Text GenericUTF8() const;
    };
}
