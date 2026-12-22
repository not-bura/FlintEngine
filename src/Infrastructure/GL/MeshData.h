#pragma once

#include "Domain/Std/Containers.h"

#include "Renderer3D.h"

namespace FlintEngine
{
    struct MeshData
    {
        FlintEngine::List<Vertex3D> vertices;
        FlintEngine::List<ui4> indices;
    };
}
