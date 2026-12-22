#pragma once
#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Text.h"

#include "Domain/Type.h"
#include <windows.h>
#include <limits>
#include <stdexcept>
#include <string>
#include <string_view>

namespace FlintEngine::Editor
{
    inline FlintStd::wstring ToWide(FlintStd::string_view text)
    {
        if (text.empty())
        {
            return {};
        }
        if (text.size() > static_cast<::size>((FlintStd::numeric_limits<si4>::max)()))
        {
            throw FlintStd::length_error("Text exceeds the Win32 conversion limit");
        }
        const auto _size = static_cast<si4>(text.size());
        FlintStd::wstring _wide(text.size(), L'\0');
        const auto _count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text.data(), _size, _wide.data(), _size);
        if (!_count)
        {
            throw FlintStd::runtime_error("Invalid UTF-8 text");
        }
        _wide.resize(_count);
        return _wide;
    }
}
