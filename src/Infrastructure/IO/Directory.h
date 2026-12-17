#pragma once
#include "Domain/Type.h"
#include "Domain/IO/Path.h"
#include <vector>

namespace FlintEngine::IO
{
    struct Entry
    {
        Utf8Text name;
        bool folder;
        ui8 bytes;
    };

    std::vector<Entry> ListDirectory(const Path& path);
}
