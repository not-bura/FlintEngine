#pragma once
#include "Domain/Scene/Transform.h"
#include "Domain/UTF8/Utf8Text.h"

namespace FlintEngine
{
    struct SceneObject
    {
        Utf8Text id;
        Utf8Text name;
        Utf8Text component;
        Transform transform;
        ui4 depth = 0;
    };
}
