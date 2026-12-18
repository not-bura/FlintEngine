#pragma once
#include "Application/Editor/CustomProperty.h"
#include "Domain/IO/Path.h"

namespace FlintEngine::Editor
{
    std::vector<CustomProperty> LoadComponents(const Path& directory);
    std::span<const CustomProperty> Components();
}
