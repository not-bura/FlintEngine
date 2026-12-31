#include "Domain/Std/Containers.h"
#include "Domain/Collections/Span.hpp"
#include "Domain/Std/Text.h"

#include <windows.h>
#include "SurfacePass.h"
#include "MeshPass.h"
#include "Infrastructure/GL/Primitives.h"

using namespace FlintEngine;
using namespace FlintEngine::Presentation;

SurfacePass::SurfacePass(RenderContext& context, const Camera3D& camera, RenderPipeline::Pass3D lights,
                         const SceneView& scene, const Runtime::SceneProgram& program, RenderPipeline& target)
    : m_context(context)
    , m_camera(camera)
    , m_scene(scene)
    , pipeline(target)
{
    m_softbox = program.Value("SoftboxIntensity");
    m_sun[0] = program.Value("SunScale", 1, 0);
    m_sun[1] = program.Value("SunScale", 1, 1);
    m_extent = program.Value("ShadowExtent", 7);
    m_focusDepth = program.Value("FocusDepth", 4);
    for (int i = 0; i < 3; ++i)
    {
        m_colors.emplace_back(program.Value("ColorRed", 1, float(i)), program.Value("ColorGreen", 1, float(i)),
                              program.Value("ColorBlue", 1, float(i)), 1.f);
    }
    static constexpr ui4 BLUR_CODE[] =
#include "soften.comp.inc"
        ;
    static constexpr ui4 MASK_CODE[] =
#include "mask.frag.inc"
        ;
    static constexpr ui4 FOCUS_CODE[] =
#include "focus.frag.inc"
        ;
    static constexpr ui4 MIX_CODE[] =
#include "focus.comp.inc"
        ;
    m_maskShader = m_context.CreatePostShader(MASK_CODE, TargetFormat::R8Unorm);
    m_blur = m_context.CreatePostShader(BLUR_CODE, TargetFormat::RGBA16Float, PostStage::Compute);
    m_focus = m_context.CreatePostShader(FOCUS_CODE);
    m_mix = m_context.CreatePostShader(MIX_CODE, TargetFormat::RGBA16Float, PostStage::Compute);

    RecordFocus();
    pipeline.Graph().SetEnabled(false);

    static constexpr ui4 AO_CODE[] =
#include "ssao.frag.inc"
        ;
    static constexpr ui4 INK_CODE[] =
#include "ink.frag.inc"
        ;
    static constexpr ui4 VIGNETTE_CODE[] =
#include "vignette.frag.inc"
        ;
    m_ao = pipeline.AddPostPass({ m_context.CreatePostShader(AO_CODE), { 1.2f, 4.f }, PostInput::RequireGBuffer }, 0);
    pipeline.SetEnabled(m_ao, false);
    m_ink = pipeline.AddPostPass({ m_context.CreatePostShader(INK_CODE), { 1.2f, 0.95f } }, 10);
    m_vignette = pipeline.AddPostPass({ m_context.CreatePostShader(VIGNETTE_CODE), { 0.8f } }, 20);
    pipeline.SetEnabled(m_ink, false);
    pipeline.SetEnabled(m_vignette, false);
    m_finish.shading = program.Value("Toon") ? ShadingModel::Toon : ShadingModel::PBR;
    m_finish.roughness = program.Value("Roughness", 0.35f);
    pipeline.AddPass(RenderPipeline::Event::BeforeScene,
                     [this, lights](Renderer3D& draw)
                     {
                         lights(draw);
                         draw.studioIntensity = m_softboxes ? m_softbox : 0.f;
                         draw.lighting.sunIntensity *= m_sun[m_finish.shading == ShadingModel::Toon];
                         draw.lighting.shadowExtent = m_extent;
                         draw.filter.opaque = m_selection ? 1u << (m_selection - 1) : 7u;
                         draw.filter.shadow = draw.filter.opaque;
                     });
    pipeline.SetOpaquePass(
        [this](Renderer3D& draw)
        {
            const auto _view = m_camera.View();
            draw.camera.verticalFov = m_camera.verticalFov;
            for (ui4 i = 0; i < 3; ++i)
            {
                if (m_scene.primitives[i].empty() || (m_selection && m_selection != i + 1))
                {
                    continue;
                }
                if (m_shapes[i] == MeshHandle::Invalid)
                {
                    const auto _data = i == 0 ? MakeTorus() : i == 1 ? MakeTetrahedron() : MakeCylinder();
                    m_shapes[i] = m_context.CreateMesh(_data.vertices, _data.indices);
                }
                auto _surface = m_finish;
                _surface.tint = m_colors[i];
                for (auto j : m_scene.primitives[i])
                {
                    auto _placed = m_scene.ModelAt(j, m_yaw, 0, { 2, 2, 2 });
                    if (m_selection)
                    {
                        _placed.SetTranslation(0, 0, m_focusDepth);
                    }
                    draw.Mesh(m_shapes[i], _view.MultiplyAffine(_placed), _surface, { 1u << i });
                }
            }
        });
}

void SurfacePass::RecordFocus()
{
    pipeline.Graph().Record(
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
            const auto _filter = [&](UTF8StringView name, float x, float y)
            {
                const auto _output = graph.CreateTexture({ { .divisor = 2 } });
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

void SurfacePass::Configure(Span<const sf4> values)
{
    m_finish.shading = values[0] ? ShadingModel::Toon : ShadingModel::PBR;
    m_finish.metallic = values[1];
    m_finish.roughness = values[2];
    m_yaw = values[3];
    m_selection = static_cast<ui4>(values[4]);
    if (m_computeMix != (values[5] != 0))
    {
        m_computeMix = !m_computeMix;
        RecordFocus();
    }
    m_softFocus = values[6] != 0;
    pipeline.Graph().SetEnabled(m_softFocus);
    pipeline.SetEnabled(m_ao, values[7] != 0);
    pipeline.SetEnabled(m_ink, values[8] != 0);
    pipeline.SetEnabled(m_vignette, values[9] != 0);
    m_softboxes = values[10] != 0;
}
