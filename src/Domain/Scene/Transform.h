#pragma once
#include "Domain/Math/Vector3.h"

namespace FlintEngine
{
    struct Transform
    {
        Vector3 position;
        Vector3 rotation;
        Vector3 scale{ 1, 1, 1 };
    };
}
