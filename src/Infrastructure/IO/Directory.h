#pragma once
#include "Domain/Std/Containers.h"

#include "Domain/Type.h"
#include "Domain/IO/Path.h"
#include <vector>

namespace FlintEngine::IO
{
    struct Entry
    {
        UTF8Text name;
        bool folder;
        ui8 bytes;
    };

    FlintEngine::List<Entry> ListDirectory(const Path& path);
}
