#pragma once
#include "Domain/Collections/Span.hpp"
#include "Domain/Scene/SceneData.h"
#include "Domain/Std/Memory.h"

namespace FlintEngine::Runtime
{
    struct WorldDocument;

    struct SceneSerializer
    {
        static SceneData Read(const UTF8Text& data, FlintStd::shared_ptr<const WorldDocument>* world = nullptr);
        static UTF8Text Write(Span<const SceneObject> objects, ::size selected, bool active,
                              const WorldDocument* world);
    };
}
