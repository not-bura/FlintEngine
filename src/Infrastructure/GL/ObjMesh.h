#pragma once
#include "Domain/IO/Path.h"

#include "Domain/Std/Filesystem.h"

#include "MeshData.h"
#include <filesystem>

namespace FlintEngine
{
    using ObjMesh = MeshData;
    ObjMesh LoadObj(const Path& path);
}
