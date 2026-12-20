#pragma once
#include "Runtime/SceneObjects.h"
#include <array>
#include "Runtime/SceneProgram.h"
#include "Runtime/WorldTransforms.h"

namespace FlintEngine::Presentation
{
    struct SceneView
    {
        const Runtime::SceneObjects& source;
        std::vector<SceneObject> animated;
        std::vector<std::shared_ptr<ComponentData>> overrides;
        std::vector<Script::Context::Field> fields;
        void Animate(const Runtime::SceneProgram::Callback& update, sf4 seconds, sf4 delta, std::span<const ui1> keys);
        const std::vector<SceneObject>& Objects() const
        {
            return animated.empty() ? source.Read() : animated;
        }
        Runtime::WorldTransforms transforms;
        std::vector<size> meshes, floors, grids, terrain;
        std::array<std::vector<size>, 3> primitives;
        void Sync(const Runtime::SceneProgram& program);
        std::vector<si4> bindings;
        size stride = 0;
        bool named = false;

        Matrix4x4 ModelAt(size index, float yaw, float tilt, const Vector3& dimensions) const;
        Transform Pose(size index) const;
    };
}
