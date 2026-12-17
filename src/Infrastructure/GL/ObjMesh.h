#pragma once

#include "MeshData.h"
#include <filesystem>

namespace FlintEngine
{
    using ObjMesh = MeshData;
    ObjMesh LoadObj(const std::filesystem::path& path);
}
