#pragma once
#include "Domain/Collections/Span.hpp"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Memory.h"

#include "Application/Scene/SceneObjects.h"
#include <array>
#include "Application/Scene/SceneProgram.h"
#include "Domain/Scene/WorldTransforms.h"

namespace FlintEngine::Presentation
{
    struct SceneView
    {
        const Runtime::SceneObjects& source;
        FlintEngine::List<SceneObject> animated;
        FlintEngine::List<FlintStd::shared_ptr<ComponentData>> overrides;
        FlintEngine::List<Script::Context::Field> fields;
        void Animate(const Runtime::SceneProgram::Callback& update, sf4 seconds, sf4 delta, Span<const ui1> keys);
        const FlintEngine::List<SceneObject>& Objects() const
        {
            return animated.empty() ? source.Read() : animated;
        }
        Runtime::WorldTransforms transforms;
        FlintEngine::List<size> meshes, floors, grids, terrain;
        FlintEngine::Array<FlintEngine::List<size>, 3> primitives;
        void Sync(const Runtime::SceneProgram& program);
        FlintEngine::List<si4> bindings;
        size stride = 0;
        bool named = false;

        Matrix4x4 ModelAt(size index, float yaw, float tilt, const Vector3& dimensions) const;
        Transform Pose(size index) const;
    };
}
