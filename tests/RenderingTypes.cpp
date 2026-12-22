#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"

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

    static_assert(TextureFootprint(1, 1, true).levels == 1);
    static_assert(TextureFootprint(1, 8, true).bytes == 60);
    static_assert(TextureFootprint(7, 5, true).bytes == (35 + 6 + 1) * 4);
    static_assert(TextureFootprint(7, 5, false).bytes == 35 * 4);
    static_assert(TextureFootprint(256, 256, true).levels == 9);
    static_assert(Material{ .blend = BlendMode::Alpha }.IsValid());
    static_assert(!Material{ .blend = static_cast<BlendMode>(2) }.IsValid());
    static_assert(Material{}.shading == ShadingModel::Lit);
    static_assert(Material{ .shading = ShadingModel::PBR, .metallic = 1.f, .roughness = 0.f }.IsValid());
    static_assert(Material{ .shading = ShadingModel::Toon }.IsValid());
    static_assert(!Material{ .shading = static_cast<ShadingModel>(4) }.IsValid());
    static_assert(!Material{ .filter = static_cast<TextureFilter>(9) }.IsValid());
    static_assert(!Material{ .metallic = -0.1f }.IsValid());
    static_assert(!Material{ .roughness = 1.1f }.IsValid());
    static_assert(!Material{ .roughness = FlintStd::numeric_limits<float>::quiet_NaN() }.IsValid());

    static_assert(GraphicsSettings{}.IsValid());
#ifdef _DEBUG
    static_assert(GraphicsSettings{ .gpuTiming = true, .debugView = DebugView::Shadow }.IsValid());
    static_assert(!GraphicsSettings{ .debugView = static_cast<DebugView>(7) }.IsValid());
#endif
    static_assert(GraphicsSettings{ .toneMapping = ToneMapping::ACESFit, .exposureEV = -2.f }.IsValid());
    static_assert(!GraphicsSettings{ .toneMapping = static_cast<ToneMapping>(3) }.IsValid());
    static_assert(!GraphicsSettings{ .exposureEV = FlintStd::numeric_limits<float>::quiet_NaN() }.IsValid());
    static_assert(!GraphicsSettings{ .bloomStrength = -1.f }.IsValid());
    static_assert(!GraphicsSettings{ .bloomThreshold = 65.f }.IsValid());
    static_assert(GraphicsSettings{ .shadowResolution = 2048 }.IsValid());
    static_assert(!GraphicsSettings{ .shadowResolution = 3 }.IsValid());
    static_assert(GraphicsSettings{}.path == RenderingPath::Forward);
    static_assert(GraphicsSettings{ .path = RenderingPath::Deferred, .samples = 4 }.IsValid());
    static_assert(!GraphicsSettings{ .path = static_cast<RenderingPath>(99) }.IsValid());
    static_assert(GraphicsSettings{ .samples = 8 }.IsValid());
    static_assert(!GraphicsSettings{ .samples = 3 }.IsValid());
    static_assert(!GraphicsSettings{ .samples = 0 }.IsValid());
    static_assert(DisplayInfo{ .supportedSampleMask = 1 | 4 }.SelectSampleCount(8) == 4);
    static_assert(DisplayInfo{ .supportedSampleMask = 1 | 4 }.SelectSampleCount(2) == 1);
    static_assert(DisplayInfo{ .supportedSampleMask = 1 | 2 | 4 }.SelectSampleCount(2) == 2);
    static_assert(GraphicsSettings{ .renderScale = 0.5f }.IsValid());
    static_assert(GraphicsSettings{ .renderScale = 2.f }.IsValid());
    static_assert(!GraphicsSettings{ .renderScale = 0.f }.IsValid());
    static_assert(!GraphicsSettings{ .contrast = FlintStd::numeric_limits<float>::quiet_NaN() }.IsValid());
    static_assert(!GraphicsSettings{ .saturation = 2.1f }.IsValid());
    static_assert(!GraphicsSettings{ .brightness = -1.f }.IsValid());

    static_assert(StreamingSettings{}.IsValid());
    static_assert(StreamingSettings{ .residentBytes = 0, .uploadBytes = 0 }.IsValid());
    static_assert(!StreamingSettings{ .maxJobs = 0 }.IsValid());
    static_assert(!StreamingSettings{ .errorPixels = -1.f }.IsValid());
    static_assert(!StreamingSettings{ .texelsPerPixel = FlintStd::numeric_limits<float>::quiet_NaN() }.IsValid());

    struct Reversed
    {
        float y, x;
    };
    template <> struct XYTraits<Reversed>
    {
        using XType = float;
        using YType = float;
        static constexpr auto m_xOffset = offsetof(Reversed, x);
        static constexpr auto m_yOffset = offsetof(Reversed, y);
    };

    static_assert(!FloatXY<Reversed> && !FloatXY<Vector2Int>);
    static_assert(!FlintStd::is_convertible_v<Vector2, Point2D>);
    static_assert(!FlintStd::is_convertible_v<ColorHDR, Color01>);
    static_assert(XYCast<Point2D>(Point2D{ 2, 3 }).y == 3);

    static_assert(!FlintStd::is_constructible_v<Color32, int, int, int>);
    static_assert(!FlintStd::is_constructible_v<Color01, float, float, float>);
    static_assert(!FlintStd::is_constructible_v<ColorHDR, float, float, float>);
    static_assert(!FlintStd::is_constructible_v<Color01, Color24>);
    static_assert(!FlintStd::is_constructible_v<Color32, Color24>);
    static_assert(!FlintStd::is_default_constructible_v<Color32> && !FlintStd::is_default_constructible_v<Color01> &&
                  !FlintStd::is_default_constructible_v<ColorHDR>);

    constexpr Color24 rgb{ 0, 127, 255 };
    static_assert(Color01{ rgb, 0.25f }.A() == 0.25f);
    static_assert(Color01{ rgb, 2.f }.A() == 1.f);
    static_assert(Color32{ rgb, 42 }.ToColor24().g == 127);
    static_assert(Color32{ rgb, 42 }.a == 42);
    static_assert(ColorHDR::From(rgb, 2.f).a == 2.f);
    static_assert(ColorHDR::From(Color01{ rgb, 0.5f }).a == 0.5f);
    static_assert(ColorHDR{ 8, -1, 2, 0.5f }.ToColor32().a == 128);
    static_assert(ColorHDR{ 8, -1, 2, 0.5f }.ToColor24().g == 0);
    static_assert(ColorHDR{ 8, -1, 2, 1 }.Saturated().R() == 1);
    static_assert(Color01{ FlintStd::numeric_limits<float>::quiet_NaN(), 0, 0, 1 }.R() == 0);
    constexpr auto packed = Color01{ -1, 0.5f, 3, 0 }.ToColor32();
    static_assert(packed.r == 0 && packed.g == 128 && packed.b == 255 && packed.a == 0);
    static_assert(
        []
        {
            for (unsigned i = 0; i < 256; ++i)
            {
                auto _byte = static_cast<ui1>(i);
                const Color32 _source{ _byte, _byte, _byte, _byte };
                const auto _result = Color01{ _source }.ToColor32();
                const auto _hdr = ColorHDR::From(_source);
                if (_hdr.ToColor32().a != i || _hdr.ToColor24().r != i ||
                    Color01{ _source.ToColor24(), 0.f }.ToColor24().b != i)
                {
                    return false;
                }

                if (_result.r != i || _result.g != i || _result.b != i || _result.a != i)
                {
                    return false;
                }
            }

            return true;
        }());
}

namespace FlintEngine::RenderGraph
{
    static_assert(Select(false, true, true, true).count == 3);
    static_assert(Select(true, false, false, false).steps[0].pass == Pass::Scene);
    static_assert(Select(true, true, false, false).count == 4);
    static_assert(Select(true, true, false, false).steps[1].reads == (Normal | Albedo | Depth));
    static_assert(Select(false, false, true, false, true).count == 5);
    static_assert(Select(true, true, false, true, true).count == 7);
    static_assert(deferredBloom[1].steps[3].pass == Pass::BloomHorizontal);
    static_assert(deferredBloom[1].steps[4].reads == Bright);
    static_assert(deferredBloom[1].steps[5].reads == Glow);
    static_assert(tracePlans[0].count == 3 && tracePlans[0].steps[0].pass == Pass::PathTrace);
    static_assert(tracePlans[1].count == 5 && tracePlans[1].steps[1].pass == Pass::BloomHorizontal);
    static_assert(deferredPlans[1].count == 5);
    static_assert(deferredPlans[1].steps[0].pass == Pass::ShadowMap);
    static_assert(deferredPlans[1].steps[1].pass == Pass::Geometry);
    static_assert(deferredPlans[1].steps[2].reads == (Normal | Albedo | Depth | Shadow));
    static_assert(deferredPlans[1].steps[3].reads == SceneColor);
    static_assert(deferredPlans[1].steps[4].reads == BackBuffer);
    static_assert(forwardPlans[0][0].steps[0].writes == SceneColor);
    static_assert(forwardPlans[2][1].steps[1].reads == Shadow);
    static_assert(forwardPlans[2][1].steps[1].writes == (SceneColor | Depth | Multisample));

    constexpr PostPass ao{ .input = PostInput::RequireGBuffer };
    static_assert(!ao.Supports(false) && ao.Supports(true));
    static_assert(PostPass{}.Supports(false) && PostPass{}.Supports(true));
    constexpr auto postPlan = WithPost(deferredBloom[1]);
    static_assert(postPlan.count == 8 && postPlan.steps[3].pass == Pass::PostProcess);
    static_assert(postPlan.steps[3].reads == SceneColor && !postPlan.steps[4].reads);
    static_assert(WithPost(tracePlans[0]).steps[1].pass == Pass::PostProcess);
    static_assert(WithPost(forwardPlans[1][1]).steps[2].pass == Pass::Composite);

    constexpr Node composite{ Pass::Composite, SceneColor, BackBuffer };
    constexpr Node cycle{ Pass::Scene, BackBuffer, SceneColor };
    constexpr Node scene{ Pass::Scene, 0, SceneColor };
    static_assert(!Compile(FlintEngine::Array{ composite }).count);
    static_assert(!Compile(FlintEngine::Array{ composite, cycle }).count);
    static_assert(!Compile(FlintEngine::Array{ scene, scene }).count);
}
