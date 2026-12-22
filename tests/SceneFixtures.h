#pragma once
#include "Domain/Std/Containers.h"
#include "Domain/Std/Text.h"

#include "Domain/Scene/SceneObject.h"
#include <span>
#include <array>

namespace FlintEngine::Samples
{
    inline constexpr FlintEngine::Array<FlintStd::string_view, 9> SampleComponents{
        "Script Shapes2D", "Script Cube",      "Script Mixed",      "Script Terrain", "Script City",
        "Script Cornell",  "Script StudioPBR", "Script StudioToon", "Script Android"
    };
}
