#pragma once
#include "Domain/IO/Path.h"
#include <string>

namespace FlintEngine::IO
{
    Path ExecutableDirectory();
    Utf8Text ReadText(const Path& path);
}
