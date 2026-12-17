#pragma once
#include "Domain/Type.h"

namespace FlintEngine
{
    enum class PresentMode
    {
        Fifo,
        Mailbox,
        Immediate
    };

    enum class ScaleFilter
    {
        Nearest,
        Linear
    };

    struct StreamingSettings
    {
        ui8 residentBytes = 64ull << 20;
        ui8 uploadBytes = 2ull << 20;
        ui4 maxJobs = 6;
        float errorPixels = 2.f;
        float texelsPerPixel = 1.f;

        constexpr bool IsValid() const noexcept
        {
            return maxJobs > 0 && maxJobs <= 64 && errorPixels > 0 && errorPixels <= 1024.f &&
                   texelsPerPixel > 0 && texelsPerPixel <= 16.f;
        }
    };

    enum class RenderingPath
    {
        Forward,
        Deferred
    };

    enum class ToneMapping : ui4
    {
        None,
        Reinhard,
        ACESFit
    };

#ifdef _DEBUG
    enum class DebugView : ui4
    {
        Shaded,
        Albedo,
        Normal,
        Roughness,
        Metallic,
        Depth,
        Shadow
    };

#endif
    struct ForwardSettings
    {
        bool depthPrepass = false;
    };

    struct GraphicsSettings
    {
        PresentMode presentMode = PresentMode::Fifo;
        ScaleFilter filter = ScaleFilter::Linear;
        RenderingPath path = RenderingPath::Forward;
        ui4 samples = 1;
        ui4 shadowResolution = 0;
        float renderScale = 1.f;
        ToneMapping toneMapping = ToneMapping::None;
        float exposureEV = 0.f;
        float bloomStrength = 0.f;
        float bloomThreshold = 1.f;
        float brightness = 1.f;
        float contrast = 1.f;
        float saturation = 1.f;
        bool frustumCulling = true;
        bool anisotropy = true;
#ifdef _DEBUG
        bool gpuTiming = false;
        DebugView debugView = DebugView::Shaded;
#endif
        StreamingSettings streaming;
        ForwardSettings forward;

        constexpr bool IsValid() const noexcept
        {
            const bool _validSamples = samples == 1 || samples == 2 || samples == 4 || samples == 8;

#ifdef _DEBUG
            if (debugView > DebugView::Shadow)
            {
                return false;
            }
#endif
            return toneMapping <= ToneMapping::ACESFit && exposureEV >= -10.f &&
                   exposureEV <= 10.f && bloomStrength >= 0.f && bloomStrength <= 4.f &&
                   bloomThreshold >= 0.f && bloomThreshold <= 64.f &&
                   (path == RenderingPath::Forward || path == RenderingPath::Deferred) && streaming.IsValid() &&
                   _validSamples &&
                   (shadowResolution == 0 || shadowResolution == 512 || shadowResolution == 1024 ||
                    shadowResolution == 2048) &&
                   (presentMode == PresentMode::Fifo || presentMode == PresentMode::Mailbox ||
                    presentMode == PresentMode::Immediate) &&
                   (filter == ScaleFilter::Nearest || filter == ScaleFilter::Linear) && renderScale >= 0.5f &&
                   renderScale <= 2.f && brightness >= 0.f && brightness <= 2.f && contrast >= 0.f &&
                   contrast <= 2.f && saturation >= 0.f && saturation <= 2.f;
        }
    };

#ifdef _DEBUG
    struct GpuTimings
    {
        bool valid = false;
        float frameMs = 0;
        float uploadMs = 0;
        float cullMs = 0;
        float shadowMs = 0;
        float sceneMs = 0;
        float lightingMs = 0;
        float postMs = 0;
        float bloomMs = 0;
        float compositeMs = 0;
    };

#endif
    struct DisplayInfo
    {
#ifdef _DEBUG
        GpuTimings timings;
#endif
        bool mipmaps = false;
        float maxAnisotropy = 1.f;
        ui4 traceSamples = 0;
#ifdef _DEBUG
        ui4 pipelineCount = 0;
        ui4 instanceBatches = 0;
        ui8 instances = 0;
        ui8 visibleInstances = 0;
        ui8 shadowInstances = 0;
        ui4 cacheBytes = 0;
#endif
        PresentMode presentMode = PresentMode::Fifo;
        ui4 samples = 1;
        ui4 supportedSampleMask = 1;
        ui4 outputWidth = 0;
        ui4 outputHeight = 0;
        ui4 sceneWidth = 0;
        ui4 sceneHeight = 0;
        ui4 imageCount = 0;

        constexpr ui4 SelectSampleCount(ui4 requested) const noexcept
        {
            for (ui4 count = 8; count > 1; count /= 2)
            {
                if (count <= requested && (supportedSampleMask & count))
                {
                    return count;
                }
            }

            return 1;
        }
    };
}
