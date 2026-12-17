#pragma once
#include "Domain/Color/Color.h"
#include "Domain/Math/Matrix3x3.h"

namespace FlintEngine
{
    struct MaskVertex
    {
        Point2D position;
        Color01 color;
        Point2D uv;
    };
}
