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
        static constexpr auto X_OFFSET = offsetof(Reversed, x);
        static constexpr auto Y_OFFSET = offsetof(Reversed, y);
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

    constexpr Color24 RGB_COLOR{ 0, 127, 255 };
    static_assert(Color01{ RGB_COLOR, 0.25f }.A() == 0.25f);
    static_assert(Color01{ RGB_COLOR, 2.f }.A() == 1.f);
    static_assert(Color32{ RGB_COLOR, 42 }.ToColor24().g == 127);
    static_assert(Color32{ RGB_COLOR, 42 }.a == 42);
    static_assert(ColorHDR::From(RGB_COLOR, 2.f).a == 2.f);
    static_assert(ColorHDR::From(Color01{ RGB_COLOR, 0.5f }).a == 0.5f);
    static_assert(ColorHDR{ 8, -1, 2, 0.5f }.ToColor32().a == 128);
    static_assert(ColorHDR{ 8, -1, 2, 0.5f }.ToColor24().g == 0);
    static_assert(ColorHDR{ 8, -1, 2, 1 }.Saturated().R() == 1);
    static_assert(Color01{ FlintStd::numeric_limits<float>::quiet_NaN(), 0, 0, 1 }.R() == 0);
    constexpr auto PACKED = Color01{ -1, 0.5f, 3, 0 }.ToColor32();
    static_assert(PACKED.r == 0 && PACKED.g == 128 && PACKED.b == 255 && PACKED.a == 0);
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
    static_assert(DEFERRED_BLOOM[1].steps[3].pass == Pass::BloomHorizontal);
    static_assert(DEFERRED_BLOOM[1].steps[4].reads == Bright);
    static_assert(DEFERRED_BLOOM[1].steps[5].reads == Glow);
    static_assert(TRACE_PLANS[0].count == 3 && TRACE_PLANS[0].steps[0].pass == Pass::PathTrace);
    static_assert(TRACE_PLANS[1].count == 5 && TRACE_PLANS[1].steps[1].pass == Pass::BloomHorizontal);
    static_assert(DEFERRED_PLANS[1].count == 5);
    static_assert(DEFERRED_PLANS[1].steps[0].pass == Pass::ShadowMap);
    static_assert(DEFERRED_PLANS[1].steps[1].pass == Pass::Geometry);
    static_assert(DEFERRED_PLANS[1].steps[2].reads == (Normal | Albedo | Depth | Shadow));
    static_assert(DEFERRED_PLANS[1].steps[3].reads == SceneColor);
    static_assert(DEFERRED_PLANS[1].steps[4].reads == BackBuffer);
    static_assert(FORWARD_PLANS[0][0].steps[0].writes == SceneColor);
    static_assert(FORWARD_PLANS[2][1].steps[1].reads == Shadow);
    static_assert(FORWARD_PLANS[2][1].steps[1].writes == (SceneColor | Depth | Multisample));

    constexpr PostPass AO{ .input = PostInput::RequireGBuffer };
    static_assert(!AO.Supports(false) && AO.Supports(true));
    static_assert(PostPass{}.Supports(false) && PostPass{}.Supports(true));
    constexpr auto POST_PLAN = WithPost(DEFERRED_BLOOM[1]);
    static_assert(POST_PLAN.count == 8 && POST_PLAN.steps[3].pass == Pass::PostProcess);
    static_assert(POST_PLAN.steps[3].reads == SceneColor && !POST_PLAN.steps[4].reads);
    static_assert(WithPost(TRACE_PLANS[0]).steps[1].pass == Pass::PostProcess);
    static_assert(WithPost(FORWARD_PLANS[1][1]).steps[2].pass == Pass::Composite);

    constexpr Node COMPOSITE{ Pass::Composite, SceneColor, BackBuffer };
    constexpr Node CYCLE{ Pass::Scene, BackBuffer, SceneColor };
    constexpr Node SCENE{ Pass::Scene, 0, SceneColor };
    static_assert(!Compile(FlintEngine::Array{ COMPOSITE }).count);
    static_assert(!Compile(FlintEngine::Array{ COMPOSITE, CYCLE }).count);
    static_assert(!Compile(FlintEngine::Array{ SCENE, SCENE }).count);
}
