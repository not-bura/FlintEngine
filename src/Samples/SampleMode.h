#pragma once
#include "Domain/Scene/SceneObject.h"
#include <span>
#include <array>

namespace FlintEngine::Samples
{
    inline constexpr std::array<std::string_view, 9> SampleComponents{
        "Sample Shapes2D", "Sample Cube",      "Sample Mixed",      "Sample Terrain", "Sample City",
        "Sample Cornell",  "Sample StudioPBR", "Sample StudioToon", "Sample Android"
    };

    inline int SampleMode(std::span<const SceneObject> objects)
    {
        for (const auto& object : objects)
        {
            for (size i = 0; i < SampleComponents.size(); ++i)
            {
                if (object.Has(SampleComponents[i]))
                {
                    return static_cast<int>(i) + 2;
                }
            }
        }
        return 0;
    }
}
