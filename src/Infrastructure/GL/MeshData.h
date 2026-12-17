#pragma once

#include "Renderer3D.h"

namespace FlintEngine
{
    struct MeshData
    {
        std::vector<Vertex3D> m_vertices;
        std::vector<ui4> m_indices;
    };
}
