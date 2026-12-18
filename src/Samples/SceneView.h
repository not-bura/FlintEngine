#pragma once
#include "Runtime/SceneObjects.h"
#include "Runtime/WorldTransforms.h"

namespace FlintEngine::Samples
{
    struct SceneView
    {
        const Runtime::SceneObjects& source;
        const std::vector<SceneObject>& Objects() const
        {
            return source.Read();
        }
        Runtime::WorldTransforms transforms;

        Matrix4x4 ModelAt(size index, float yaw, float tilt, const Vector3& dimensions) const;
        Transform Pose(size index) const;
    };
}
