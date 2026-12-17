#pragma once
#include "Domain/Math/Vector3.h"

namespace FlintEngine
{
    struct Transform
    {
        Vector3 m_position;
        Vector3 m_rotation;
        Vector3 m_scale{ 1, 1, 1 };
    };
}
