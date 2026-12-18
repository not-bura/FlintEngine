#pragma once

#include "SceneView.h"
#include "Infrastructure/GL/Camera3D.h"
#include <span>
#include "Infrastructure/GL/RenderContext.h"
#include "Infrastructure/GL/Renderer3D.h"

namespace FlintEngine::Samples
{
    Matrix4x4 Model(float yaw, float tilt, const Vector3& position);

    class MeshSamples
    {
    private:
        RenderContext& m_context;
        MeshHandle m_cube = MeshHandle::Invalid;
        InstanceHandle m_city = InstanceHandle::Invalid;
        TextureHandle m_checker = TextureHandle::None;
        Material m_material;
        bool m_glass = false;

    public:
        explicit MeshSamples(RenderContext& context)
            : m_context(context)
        {
        }

        void Preview(Renderer3D& draw, const Camera3D& camera, float angle, const SceneView* scene);
        void City(Renderer3D& draw, const Camera3D& camera, const SceneView* scene);
        void ToggleGlass() noexcept
        {
            m_glass = !m_glass;
        }
        void CycleMaterial();
        void CycleTexture();
    };
}
