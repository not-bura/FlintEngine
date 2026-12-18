#pragma once
#include "Domain/Scene/Transform.h"
#include "Domain/UTF8/UTF8Text.h"

namespace FlintEngine
{
    struct SceneObject
    {
        UTF8Text id;
        UTF8Text name;
        UTF8Text component;
        Transform transform;
        ui4 depth = 0;
    };
}
