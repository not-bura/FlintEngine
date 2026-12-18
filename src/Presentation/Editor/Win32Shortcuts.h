#pragma once
#include "Domain/IO/Path.h"
#include <windows.h>

namespace FlintEngine::Editor
{
    Path PersonalShortcutPath(const Path& settings);
    UTF8Text ShortcutKey(WPARAM key, bool ctrl, bool alt, bool shift);
    UTF8Text ShortcutKey(WPARAM key);
}
