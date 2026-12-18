#pragma once
#include "SceneSession.h"
#include <array>

namespace FlintEngine::Editor
{
    inline constexpr std::array<std::string_view, 9> SampleComponents{
        "Sample Shapes2D", "Sample Cube",      "Sample Mixed",      "Sample Terrain", "Sample City",
        "Sample Cornell",  "Sample StudioPBR", "Sample StudioToon", "Sample Android"
    };

    inline int SampleMode(const SceneSession& scene)
    {
        if (scene.Active())
        {
            for (const auto& object : scene.Objects())
            {
                for (size i = 0; i < SampleComponents.size(); ++i)
                {
                    if (object.component.View() == SampleComponents[i])
                    {
                        return static_cast<int>(i) + 2;
                    }
                }
            }
        }
        return 0;
    }
}
