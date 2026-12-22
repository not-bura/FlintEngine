#include "Text.h"

namespace FlintStd
{
    std::string NativeString(string_view text)
    {
        return { text.data(), text.size() };
    }

    string FromNativeString(const std::string& text)
    {
        return { text.data(), text.size() };
    }
}
