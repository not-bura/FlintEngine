#pragma once

#include "Domain/Std/Containers.h"

#include "SceneView.h"
#include "Application/Scene/SceneProgram.h"
#include "Infrastructure/GL/Camera3D.h"
#include <span>
#include "Infrastructure/GL/RenderContext.h"
#include "Infrastructure/GL/Renderer3D.h"

namespace FlintEngine::Presentation
{

    class MeshPass
    {
    private:
        RenderContext& m_context;
        const Runtime::SceneProgram& m_program;
        MeshHandle m_cube = MeshHandle::Invalid;
        InstanceHandle m_grid = InstanceHandle::Invalid;
        TextureHandle m_checker = TextureHandle::None;
        Material m_material;
        bool m_glass = false;
        sf4 m_far;
        sf4 m_floor, m_width, m_height;
        struct Pane
        {
            sf4 x, z;
            Color01 color;
        };
        FlintEngine::List<Pane> m_panes;
        void DrawGlass(Renderer3D& draw, const Matrix4x4& view);

    public:
        explicit MeshPass(RenderContext& context, const Runtime::SceneProgram& program)
            : m_context(context)
            , m_program(program)
            , m_far(program.Value("FarPlane", 90))
            , m_floor(program.Value("FloorIntensity", 1))
            , m_width(program.Value("PaneWidth", 1))
            , m_height(program.Value("PaneHeight", 1))
        {
        }

        void Preview(Renderer3D& draw, const Camera3D& camera, const SceneView& scene);
        void Grid(Renderer3D& draw, const Camera3D& camera, const SceneView& scene);
        void Configure(bool glass, ui4 shading, ui4 texture);
    };
}
