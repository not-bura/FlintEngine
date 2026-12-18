#pragma once
#include "Domain/Scene/SceneObject.h"
#include <vector>

namespace FlintEngine::Runtime
{
    struct SceneData
    {
        std::vector<SceneObject> objects;
        size selected = 0;
        bool active = true;

        static std::vector<SceneObject> Defaults();
        static SceneData Read(const UTF8Text& data);
        static bool ValidName(const UTF8Text& name);
    };
}
