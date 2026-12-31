#pragma once
#include "Domain/Collections/Span.hpp"
#include "Domain/Std/Containers.h"

#include "Application/Editor/CustomProperty.h"
#include "Domain/IO/Path.h"

namespace FlintEngine::Editor
{
    FlintEngine::List<CustomProperty> LoadComponents(const Path& directory);
    Span<const CustomProperty> Components();
}
