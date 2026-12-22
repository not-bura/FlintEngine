#pragma once
#include "Domain/Std/Streams.h"

#include "Application/Editor/SceneSession.h"
#include <iosfwd>

namespace FlintEngine::Editor
{
    void InspectScene(const SceneSession& scene, FlintStd::ostream& output);
}
