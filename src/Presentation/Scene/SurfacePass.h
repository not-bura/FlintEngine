#pragma once
#include "Domain/Collections/Span.hpp"

#include "Domain/Std/Containers.h"

#include "SceneView.h"
#include "Application/Scene/SceneProgram.h"
#include <vector>
#include "Infrastructure/GL/Camera3D.h"
#include "Infrastructure/GL/RenderPipeline.h"

namespace FlintEngine::Presentation
{
    class SurfacePass
    {
    private:
        RenderContext& m_context;
        const Camera3D& m_camera;
        const SceneView& m_scene;
        FlintEngine::List<Color01> m_colors;
        sf4 m_softbox, m_sun[2], m_extent, m_focusDepth;
        MeshHandle m_shapes[3]{ MeshHandle(0), MeshHandle(0), MeshHandle(0) };
        Material m_finish;
        ui4 m_selection = 0;
        float m_yaw = 0.f;
        bool m_softboxes = true;
        bool m_softFocus = false;
        bool m_computeMix = false;
        PostShader m_maskShader;
        PostShader m_blur;
        PostShader m_focus;
        PostShader m_mix;
        RenderPipeline::PassId m_ao;
        RenderPipeline::PassId m_ink;
        RenderPipeline::PassId m_vignette;

        void RecordFocus();

    public:
        RenderPipeline& pipeline;

        SurfacePass(RenderContext& context, const Camera3D& camera, RenderPipeline::Pass3D lights,
                    const SceneView& scene, const Runtime::SceneProgram& program, RenderPipeline& target);
        SurfacePass(const SurfacePass&) = delete;
        SurfacePass& operator = (const SurfacePass&) = delete;

        void Configure(Span<const sf4> values);
    };
}
