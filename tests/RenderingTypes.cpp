#include "Infrastructure/GL/Material.h"
#include "Infrastructure/GL/RenderContext.h"
#include "Infrastructure/GL/RenderGraph.h"
#include "Domain/Math/Point2DConversions.h"
#include "Domain/Color/Color.h"
#include "Infrastructure/GL/GraphicsSettings.h"
#include <limits>

namespace FlintEngine
{
    static_assert(sizeof(ui1) == 1 && sizeof(ui2) == 2 && sizeof(ui4) == 4 && sizeof(ui8) == 8);

    static_assert(TextureFootprint(1, 1, true).m_levels == 1);
    static_assert(TextureFootprint(1, 8, true).m_bytes == 60);
    static_assert(TextureFootprint(7, 5, true).m_bytes == (35 + 6 + 1) * 4);
    static_assert(TextureFootprint(7, 5, false).m_bytes == 35 * 4);
    static_assert(TextureFootprint(256, 256, true).m_levels == 9);
    static_assert(Material{ .m_blend = BlendMode::Alpha }.IsValid());
    static_assert(!Material{ .m_blend = static_cast<BlendMode>(2) }.IsValid());
    static_assert(Material{}.m_shading == ShadingModel::Lit);
    static_assert(Material{ .m_shading = ShadingModel::PBR, .m_metallic = 1.f, .m_roughness = 0.f }.IsValid());
    static_assert(Material{ .m_shading = ShadingModel::Toon }.IsValid());
    static_assert(!Material{ .m_shading = static_cast<ShadingModel>(4) }.IsValid());
    static_assert(!Material{ .m_filter = static_cast<TextureFilter>(9) }.IsValid());
    static_assert(!Material{ .m_metallic = -0.1f }.IsValid());
    static_assert(!Material{ .m_roughness = 1.1f }.IsValid());
    static_assert(!Material{ .m_roughness = std::numeric_limits<float>::quiet_NaN() }.IsValid());

    static_assert(GraphicsSettings{}.IsValid());
#ifdef _DEBUG
    static_assert(GraphicsSettings{ .m_gpuTiming = true, .m_debugView = DebugView::Shadow }.IsValid());
    static_assert(!GraphicsSettings{ .m_debugView = static_cast<DebugView>(7) }.IsValid());
#endif
    static_assert(GraphicsSettings{ .m_toneMapping = ToneMapping::ACESFit, .m_exposureEV = -2.f }.IsValid());
    static_assert(!GraphicsSettings{ .m_toneMapping = static_cast<ToneMapping>(3) }.IsValid());
    static_assert(!GraphicsSettings{ .m_exposureEV = std::numeric_limits<float>::quiet_NaN() }.IsValid());
    static_assert(!GraphicsSettings{ .m_bloomStrength = -1.f }.IsValid());
    static_assert(!GraphicsSettings{ .m_bloomThreshold = 65.f }.IsValid());
    static_assert(GraphicsSettings{ .m_shadowResolution = 2048 }.IsValid());
    static_assert(!GraphicsSettings{ .m_shadowResolution = 3 }.IsValid());
    static_assert(GraphicsSettings{}.m_path == RenderingPath::Forward);
    static_assert(GraphicsSettings{ .m_path = RenderingPath::Deferred, .m_samples = 4 }.IsValid());
    static_assert(!GraphicsSettings{ .m_path = static_cast<RenderingPath>(99) }.IsValid());
    static_assert(GraphicsSettings{ .m_samples = 8 }.IsValid());
    static_assert(!GraphicsSettings{ .m_samples = 3 }.IsValid());
    static_assert(!GraphicsSettings{ .m_samples = 0 }.IsValid());
    static_assert(DisplayInfo{ .m_supportedSampleMask = 1 | 4 }.SelectSampleCount(8) == 4);
    static_assert(DisplayInfo{ .m_supportedSampleMask = 1 | 4 }.SelectSampleCount(2) == 1);
    static_assert(DisplayInfo{ .m_supportedSampleMask = 1 | 2 | 4 }.SelectSampleCount(2) == 2);
    static_assert(GraphicsSettings{ .m_renderScale = 0.5f }.IsValid());
    static_assert(GraphicsSettings{ .m_renderScale = 2.f }.IsValid());
    static_assert(!GraphicsSettings{ .m_renderScale = 0.f }.IsValid());
    static_assert(!GraphicsSettings{ .m_contrast = std::numeric_limits<float>::quiet_NaN() }.IsValid());
    static_assert(!GraphicsSettings{ .m_saturation = 2.1f }.IsValid());
    static_assert(!GraphicsSettings{ .m_brightness = -1.f }.IsValid());

    static_assert(StreamingSettings{}.IsValid());
    static_assert(StreamingSettings{ .m_residentBytes = 0, .m_uploadBytes = 0 }.IsValid());
    static_assert(!StreamingSettings{ .m_maxJobs = 0 }.IsValid());
    static_assert(!StreamingSettings{ .m_errorPixels = -1.f }.IsValid());
    static_assert(!StreamingSettings{ .m_texelsPerPixel = std::numeric_limits<float>::quiet_NaN() }.IsValid());

    struct Reversed
    {
        float m_y, m_x;
    };
    template <> struct XYTraits<Reversed>
    {
        using XType = float;
        using YType = float;
        static constexpr auto m_xOffset = offsetof(Reversed, m_x);
        static constexpr auto m_yOffset = offsetof(Reversed, m_y);
    };

    static_assert(!FloatXY<Reversed> && !FloatXY<Vector2Int>);
    static_assert(!std::is_convertible_v<Vector2, Point2D>);
    static_assert(!std::is_convertible_v<ColorHDR, Color01>);
    static_assert(XYCast<Point2D>(Point2D{ 2, 3 }).m_y == 3);

    static_assert(!std::is_constructible_v<Color32, int, int, int>);
    static_assert(!std::is_constructible_v<Color01, float, float, float>);
    static_assert(!std::is_constructible_v<ColorHDR, float, float, float>);
    static_assert(!std::is_constructible_v<Color01, Color24>);
    static_assert(!std::is_constructible_v<Color32, Color24>);
    static_assert(!std::is_default_constructible_v<Color32> && !std::is_default_constructible_v<Color01> &&
                  !std::is_default_constructible_v<ColorHDR>);

    constexpr Color24 rgb{ 0, 127, 255 };
    static_assert(Color01{ rgb, 0.25f }.A() == 0.25f);
    static_assert(Color01{ rgb, 2.f }.A() == 1.f);
    static_assert(Color32{ rgb, 42 }.ToColor24().m_g == 127);
    static_assert(Color32{ rgb, 42 }.m_a == 42);
    static_assert(ColorHDR::From(rgb, 2.f).m_a == 2.f);
    static_assert(ColorHDR::From(Color01{ rgb, 0.5f }).m_a == 0.5f);
    static_assert(ColorHDR{ 8, -1, 2, 0.5f }.ToColor32().m_a == 128);
    static_assert(ColorHDR{ 8, -1, 2, 0.5f }.ToColor24().m_g == 0);
    static_assert(ColorHDR{ 8, -1, 2, 1 }.Saturated().R() == 1);
    static_assert(Color01{ std::numeric_limits<float>::quiet_NaN(), 0, 0, 1 }.R() == 0);
    constexpr auto packed = Color01{ -1, 0.5f, 3, 0 }.ToColor32();
    static_assert(packed.m_r == 0 && packed.m_g == 128 && packed.m_b == 255 && packed.m_a == 0);
    static_assert(
        []
        {
            for (unsigned i = 0; i < 256; ++i)
            {
                auto _byte = static_cast<ui1>(i);
                const Color32 _source{ _byte, _byte, _byte, _byte };
                const auto _result = Color01{ _source }.ToColor32();
                const auto _hdr = ColorHDR::From(_source);
                if (_hdr.ToColor32().m_a != i || _hdr.ToColor24().m_r != i ||
                    Color01{ _source.ToColor24(), 0.f }.ToColor24().m_b != i)
                {
                    return false;
                }

                if (_result.m_r != i || _result.m_g != i || _result.m_b != i || _result.m_a != i)
                {
                    return false;
                }
            }

            return true;
        }());
}

namespace FlintEngine::RenderGraph
{
    static_assert(Select(false, true, true, true).m_count == 3);
    static_assert(Select(true, false, false, false).m_steps[0].m_pass == Pass::Scene);
    static_assert(Select(true, true, false, false).m_count == 4);
    static_assert(Select(true, true, false, false).m_steps[1].m_reads == (Normal | Albedo | Depth));
    static_assert(Select(false, false, true, false, true).m_count == 5);
    static_assert(Select(true, true, false, true, true).m_count == 7);
    static_assert(deferredBloom[1].m_steps[3].m_pass == Pass::BloomHorizontal);
    static_assert(deferredBloom[1].m_steps[4].m_reads == Bright);
    static_assert(deferredBloom[1].m_steps[5].m_reads == Glow);
    static_assert(tracePlans[0].m_count == 3 && tracePlans[0].m_steps[0].m_pass == Pass::PathTrace);
    static_assert(tracePlans[1].m_count == 5 && tracePlans[1].m_steps[1].m_pass == Pass::BloomHorizontal);
    static_assert(deferredPlans[1].m_count == 5);
    static_assert(deferredPlans[1].m_steps[0].m_pass == Pass::ShadowMap);
    static_assert(deferredPlans[1].m_steps[1].m_pass == Pass::Geometry);
    static_assert(deferredPlans[1].m_steps[2].m_reads == (Normal | Albedo | Depth | Shadow));
    static_assert(deferredPlans[1].m_steps[3].m_reads == SceneColor);
    static_assert(deferredPlans[1].m_steps[4].m_reads == BackBuffer);
    static_assert(forwardPlans[0][0].m_steps[0].m_writes == SceneColor);
    static_assert(forwardPlans[2][1].m_steps[1].m_reads == Shadow);
    static_assert(forwardPlans[2][1].m_steps[1].m_writes == (SceneColor | Depth | Multisample));

    constexpr PostPass ao{ .m_input = PostInput::RequireGBuffer };
    static_assert(!ao.Supports(false) && ao.Supports(true));
    static_assert(PostPass{}.Supports(false) && PostPass{}.Supports(true));
    constexpr auto postPlan = WithPost(deferredBloom[1]);
    static_assert(postPlan.m_count == 8 && postPlan.m_steps[3].m_pass == Pass::PostProcess);
    static_assert(postPlan.m_steps[3].m_reads == SceneColor && !postPlan.m_steps[4].m_reads);
    static_assert(WithPost(tracePlans[0]).m_steps[1].m_pass == Pass::PostProcess);
    static_assert(WithPost(forwardPlans[1][1]).m_steps[2].m_pass == Pass::Composite);

    constexpr Node composite{ Pass::Composite, SceneColor, BackBuffer };
    constexpr Node cycle{ Pass::Scene, BackBuffer, SceneColor };
    constexpr Node scene{ Pass::Scene, 0, SceneColor };
    static_assert(!Compile(std::array{ composite }).m_count);
    static_assert(!Compile(std::array{ composite, cycle }).m_count);
    static_assert(!Compile(std::array{ scene, scene }).m_count);
}
