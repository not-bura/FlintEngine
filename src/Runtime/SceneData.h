#pragma once
#include "Domain/Std/Containers.h"

#include "Domain/Scene/SceneObject.h"
#include <vector>

namespace FlintEngine::Runtime
{
    struct SceneData
    {
        FlintEngine::List<SceneObject> objects;
        size selected = 0;
        bool active = true;

        static FlintEngine::List<SceneObject> Defaults();
        static SceneData Read(const UTF8Text& data);
        static bool ValidName(const UTF8Text& name);
    };
}
