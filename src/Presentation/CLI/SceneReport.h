#pragma once
#include "Application/Editor/SceneSession.h"
#include <iosfwd>

namespace FlintEngine::Editor
{
    void InspectScene(const SceneSession& scene, std::ostream& output);
}
