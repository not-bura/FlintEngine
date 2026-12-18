#pragma once
#include "Domain/IO/Path.h"

namespace FlintEngine::IO
{
    enum class ToolAsset
    {
        Editor,
        Command,
        Component,
        Icon
    };

    Path AssetDirectory(ToolAsset kind);
}
