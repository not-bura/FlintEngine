#include <windows.h>
#include "StudioSample.h"
#include "MeshSamples.h"
#include "Infrastructure/GL/Primitives.h"

using namespace FlintEngine;
using namespace FlintEngine::Samples;

StudioSample::StudioSample(RenderContext& context, const Camera3D& camera, RenderPipeline::Pass3D lights)
    : m_context(context)
    , m_camera(camera)
{
    static constexpr ui4 _blurCode[] =
#include "soften.comp.inc"
        ;
    static constexpr ui4 _maskCode[] =
#include "mask.frag.inc"
        ;
    static constexpr ui4 _focusCode[] =
#include "focus.frag.inc"
        ;
    static constexpr ui4 _mixCode[] =
#include "focus.comp.inc"
        ;
    m_maskShader = m_context.CreatePostShader(_maskCode, TargetFormat::R8Unorm);
    m_blur = m_context.CreatePostShader(_blurCode, TargetFormat::RGBA16Float, PostStage::Compute);
    m_focus = m_context.CreatePostShader(_focusCode);
    m_mix = m_context.CreatePostShader(_mixCode, TargetFormat::RGBA16Float, PostStage::Compute);

    RecordFocus();
    m_pipeline.Graph().SetEnabled(false);

    static constexpr ui4 _aoCode[] =
#include "ssao.frag.inc"
        ;
    static constexpr ui4 _inkCode[] =
#include "ink.frag.inc"
        ;
    static constexpr ui4 _vignetteCode[] =
#include "vignette.frag.inc"
        ;
    m_ao = m_pipeline.AddPostPass({ m_context.CreatePostShader(_aoCode), { 1.2f, 4.f }, PostInput::RequireGBuffer }, 0);
    m_pipeline.SetEnabled(m_ao, false);
    m_ink = m_pipeline.AddPostPass({ m_context.CreatePostShader(_inkCode), { 1.2f, 0.95f } }, 10);
    m_vignette = m_pipeline.AddPostPass({ m_context.CreatePostShader(_vignetteCode), { 0.8f } }, 20);
    m_pipeline.SetEnabled(m_ink, false);
    m_pipeline.SetEnabled(m_vignette, false);
    m_finish.m_shading = ShadingModel::PBR;
    m_finish.m_roughness = 0.35f;
    m_pipeline.AddPass(RenderPipeline::Event::BeforeScene,
                       [this, lights](Renderer3D& draw)
                       {
                           lights(draw);
                           draw.m_studioIntensity = m_softboxes ? 0.85f : 0.f;
                           draw.m_lighting.m_sunIntensity *= m_finish.m_shading == ShadingModel::PBR ? 0.85f : 1.2f;
                           draw.m_lighting.m_shadowExtent = 7.f;
                           draw.m_filter.m_opaque = m_selection ? 1u << (m_selection - 1) : 7u;
                           draw.m_filter.m_shadow = draw.m_filter.m_opaque;
                       });
    m_pipeline.SetOpaquePass(
        [this](Renderer3D& draw)
        {
            if (m_shapes[0] == MeshHandle::Invalid)
            {
                const auto _upload = [&](const MeshData& data)
                { return m_context.CreateMesh(data.m_vertices, data.m_indices); };
                m_shapes[0] = _upload(MakeTorus());
                m_shapes[1] = _upload(MakeTetrahedron());
                m_shapes[2] = _upload(MakeCylinder());
            }

            const auto _view = m_camera.View();
            draw.m_camera.m_verticalFov = m_camera.m_verticalFov;
            const Vector3 _positions[]{ { 0, 1.25f, 5.6f }, { -1.35f, -1.15f, 5.6f }, { 1.35f, -1.15f, 5.6f } };
            const Color01 _colors[]{ { 0.96f, 0.44f, 0.14f, 1.f },
                                     { 0.19f, 0.68f, 0.8f, 1.f },
                                     { 0.66f, 0.35f, 0.88f, 1.f } };
            for (ui4 i = 0; i < 3; ++i)
            {
                const auto _p = m_selection ? Vector3{ 0, 0, 3.6f } : _positions[i];
                const float _angle = m_yaw + (i == 1 ? -0.22f : 0.f);
                const float _tilt = i == 0 ? -0.84f : -0.33f;
                const auto _model = Model(_angle, _tilt, _p);
                auto _surface = m_finish;
                _surface.m_tint = _colors[i];
                draw.Mesh(m_shapes[i], _view.MultiplyAffine(_model), _surface, { 1u << i });
            }
        });
}

void StudioSample::RecordFocus()
{
    m_pipeline.Graph().Record(
        [&](RenderGraph::DynamicGraph& graph)
        {
            using RenderGraph::Target;
            const auto _mask = graph.CreateTexture({ { 256, 256 }, TargetFormat::R8Unorm });
            graph.AddRasterPass("Focus mask", m_maskShader,
                                [&](auto& pass)
                                {
                                    pass.SetRenderAttachment(_mask);
                                    pass.SetParameters(0.2f, 0.43f);
                                });

            auto _source = Target::Scene;
            const auto _filter = [&](std::string_view name, float x, float y)
            {
                const auto _output = graph.CreateTexture({ { .m_divisor = 2 } });
                graph.AddComputePass(name, m_blur,
                                     [&](auto& pass)
                                     {
                                         pass.UseTexture(_source);
                                         pass.WriteTexture(_output);
                                         pass.SetParameters(x, y);
                                     });
                _source = _output;
            };

            // NOTE: Four logical textures share two alternating half-resolution images.
            _filter("Blur X", 3.f, 0.f);
            _filter("Blur Y", 0.f, 1.5f);
            _filter("Refine X", 1.25f, 0.f);
            _filter("Refine Y", 0.f, 1.25f);

            const auto _inputs = [&](auto& pass)
            {
                pass.UseTexture(Target::Scene);
                pass.UseTexture(_source, 1);
                pass.UseTexture(_mask, 2);
                pass.SetParameters(1.f);
            };
            if (m_computeMix)
            {
                graph.AddComputePass("Focus composite", m_mix,
                                     [&](auto& pass)
                                     {
                                         _inputs(pass);
                                         pass.WriteTexture(Target::Result);
                                     });
            }
            else
            {
                graph.AddRasterPass("Focus composite", m_focus,
                                    [&](auto& pass)
                                    {
                                        _inputs(pass);
                                        pass.SetRenderAttachment(Target::Result);
                                    });
            }
        });
}

bool StudioSample::HandleKey(ui4 key)
{
    switch (key)
    {
    case 'M':
        m_finish.m_shading = m_finish.m_shading == ShadingModel::PBR ? ShadingModel::Toon : ShadingModel::PBR;
        break;
    case 'U':
        m_finish.m_metallic = 1.f - m_finish.m_metallic;
        break;
    case 'I':
        m_finish.m_roughness = m_finish.m_roughness == 0.35f ? 0.75f : m_finish.m_roughness == 0.75f ? 0.15f : 0.35f;
        break;
    case 'O':
        m_yaw += 0.39269908f;
        break;
    case '0':
        m_selection = (m_selection + 1) % 4;
        break;
    case VK_OEM_PERIOD:
        m_computeMix = !m_computeMix;
        RecordFocus();
        break;
    case '1':
        m_softFocus = !m_softFocus;
        m_pipeline.Graph().SetEnabled(m_softFocus);
        break;
    case 'F':
        m_occlusion = !m_occlusion;
        m_pipeline.SetEnabled(m_ao, m_occlusion);
        break;
    case 'X':
        m_outline = !m_outline;
        m_pipeline.SetEnabled(m_ink, m_outline);
        break;
    case 'Z':
        m_fade = !m_fade;
        m_pipeline.SetEnabled(m_vignette, m_fade);
        break;
    case 'Y':
        m_softboxes = !m_softboxes;
        break;
    default:
        return false;
    }
    return true;
}
