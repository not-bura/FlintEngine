#pragma once

#include "MeshData.h"

namespace FlintEngine
{
    MeshData MakeTorus(ui4 rings = 96, ui4 sides = 40);
    MeshData MakeCylinder(ui4 sides = 64);
    MeshData MakeTetrahedron();
}
