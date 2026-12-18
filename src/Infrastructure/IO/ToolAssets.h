#pragma once
#include "Domain/IO/Path.h"

namespace FlintEngine::IO
{
    enum class ToolAsset
    {
        Editor,
        Command,
        Icon
    };

    Path AssetDirectory(ToolAsset kind);
}
