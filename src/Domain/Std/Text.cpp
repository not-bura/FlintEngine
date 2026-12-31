#include "Text.h"

namespace FlintStd
{
    std::string NativeString(FlintEngine::UTF8StringView text)
    {
        return { text.data(), text.size() };
    }

    FlintEngine::UTF8String FromNativeString(const std::string& text)
    {
        return { text.data(), text.size() };
    }
}
