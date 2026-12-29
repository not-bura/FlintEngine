#pragma once
#include "Domain/IO/Path.h"
#include <string>

namespace FlintEngine::IO
{
    Path ExecutableDirectory();
    Path StartupWorld(const Path& path);
    UTF8Text ReadText(const Path& path);
}
