#pragma once

#include "Infrastructure/GL/Camera3D.h"
#include "Infrastructure/GL/RenderContext.h"
#include "Infrastructure/GL/Renderer3D.h"

namespace FlintEngine::Samples
{
    Matrix4x4 Model(float yaw, float tilt, const Vector3& position);

    class MeshSamples
    {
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

        void Preview(Renderer3D& draw, const Camera3D& camera, float angle);
        void City(Renderer3D& draw, const Camera3D& camera);
        void ToggleGlass() noexcept
        {
            m_glass = !m_glass;
        }
        void CycleMaterial();
        void CycleTexture();
    };
}
