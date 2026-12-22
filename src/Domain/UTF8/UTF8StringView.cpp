#include "UTF8StringView.h"

namespace FlintEngine
{
    UTF8StringView::UTF8StringView(const char8_t* source, ::size length) noexcept
        : UTF8StringView(reinterpret_cast<const char*>(source), length)
    {
    }

    UTF8StringView::UTF8StringView(const char8_t* source) noexcept
        : UTF8StringView(reinterpret_cast<const char*>(source))
    {
    }
}
