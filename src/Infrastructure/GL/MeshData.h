#pragma once

#include "Renderer3D.h"

namespace FlintEngine
{
    struct MeshData
    {
        std::vector<Vertex3D> vertices;
        std::vector<ui4> indices;
    };
}
