#pragma once

#include "Domain/Scene/SceneObject.h"
#include <vector>
#include "Infrastructure/GL/Camera3D.h"
#include "Infrastructure/GL/RenderPipeline.h"

namespace FlintEngine::Samples
{
    class StudioSample
    {
    private:
        RenderContext& m_context;
        const Camera3D& m_camera;
        const std::vector<SceneObject>* m_objects;
        MeshHandle m_shapes[3]{};
        Material m_finish;
        ui4 m_selection = 0;
        float m_yaw = 0.f;
        bool m_softboxes = true;
        bool m_softFocus = false;
        bool m_computeMix = false;
        bool m_outline = false;
        bool m_occlusion = false;
        bool m_fade = false;
        PostShader m_maskShader;
        PostShader m_blur;
        PostShader m_focus;
        PostShader m_mix;
        RenderPipeline::PassId m_ao;
        RenderPipeline::PassId m_ink;
        RenderPipeline::PassId m_vignette;

        void RecordFocus();

    public:
        RenderPipeline pipeline{};

        StudioSample(RenderContext& context, const Camera3D& camera, RenderPipeline::Pass3D lights,
                     const std::vector<SceneObject>* objects);
        StudioSample(const StudioSample&) = delete;
        StudioSample& operator=(const StudioSample&) = delete;

        bool HandleKey(ui4 key);
        void SetShading(ShadingModel model)
        {
            m_finish.shading = model;
        }
    };
}
