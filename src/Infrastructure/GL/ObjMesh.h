#pragma once

#include "Domain/Std/Filesystem.h"

#include "MeshData.h"
#include <filesystem>

namespace FlintEngine
{
    using ObjMesh = MeshData;
    ObjMesh LoadObj(const FlintStd::filesystem::path& path);
}
