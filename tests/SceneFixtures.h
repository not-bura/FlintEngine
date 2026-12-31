#pragma once
#include "Domain/Std/Containers.h"
#include "Domain/Std/Text.h"

#include "Domain/Scene/SceneObject.h"
#include <span>
#include <array>

namespace FlintEngine::Samples
{
    inline constexpr FlintEngine::Array<FlintEngine::UTF8StringView, 9> SAMPLE_COMPONENTS{
        "Script Shapes2D", "Script Cube",      "Script Mixed",      "Script Terrain", "Script City",
        "Script Cornell",  "Script StudioPBR", "Script StudioToon", "Script Android"
    };
}
