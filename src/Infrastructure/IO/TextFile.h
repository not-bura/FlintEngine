#pragma once
#include "Domain/IO/Path.h"
#include <string>

namespace FlintEngine::IO
{
    Path ExecutableDirectory();
    UTF8Text ReadText(const Path& path);
}
