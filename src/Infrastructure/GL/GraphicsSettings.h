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
        ui8 m_residentBytes = 64ull << 20;
        ui8 m_uploadBytes = 2ull << 20;
        ui4 m_maxJobs = 6;
        float m_errorPixels = 2.f;
        float m_texelsPerPixel = 1.f;

        constexpr bool IsValid() const noexcept
        {
            return m_maxJobs > 0 && m_maxJobs <= 64 && m_errorPixels > 0 && m_errorPixels <= 1024.f &&
                   m_texelsPerPixel > 0 && m_texelsPerPixel <= 16.f;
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
        bool m_depthPrepass = false;
    };

    struct GraphicsSettings
    {
        PresentMode m_presentMode = PresentMode::Fifo;
        ScaleFilter m_filter = ScaleFilter::Linear;
        RenderingPath m_path = RenderingPath::Forward;
        ui4 m_samples = 1;
        ui4 m_shadowResolution = 0;
        float m_renderScale = 1.f;
        ToneMapping m_toneMapping = ToneMapping::None;
        float m_exposureEV = 0.f;
        float m_bloomStrength = 0.f;
        float m_bloomThreshold = 1.f;
        float m_brightness = 1.f;
        float m_contrast = 1.f;
        float m_saturation = 1.f;
        bool m_frustumCulling = true;
        bool m_anisotropy = true;
#ifdef _DEBUG
        bool m_gpuTiming = false;
        DebugView m_debugView = DebugView::Shaded;
#endif
        StreamingSettings m_streaming;
        ForwardSettings m_forward;

        constexpr bool IsValid() const noexcept
        {
            const bool _validSamples = m_samples == 1 || m_samples == 2 || m_samples == 4 || m_samples == 8;

#ifdef _DEBUG
            if (m_debugView > DebugView::Shadow)
            {
                return false;
            }
#endif
            return m_toneMapping <= ToneMapping::ACESFit && m_exposureEV >= -10.f &&
                   m_exposureEV <= 10.f && m_bloomStrength >= 0.f && m_bloomStrength <= 4.f &&
                   m_bloomThreshold >= 0.f && m_bloomThreshold <= 64.f &&
                   (m_path == RenderingPath::Forward || m_path == RenderingPath::Deferred) && m_streaming.IsValid() &&
                   _validSamples &&
                   (m_shadowResolution == 0 || m_shadowResolution == 512 || m_shadowResolution == 1024 ||
                    m_shadowResolution == 2048) &&
                   (m_presentMode == PresentMode::Fifo || m_presentMode == PresentMode::Mailbox ||
                    m_presentMode == PresentMode::Immediate) &&
                   (m_filter == ScaleFilter::Nearest || m_filter == ScaleFilter::Linear) && m_renderScale >= 0.5f &&
                   m_renderScale <= 2.f && m_brightness >= 0.f && m_brightness <= 2.f && m_contrast >= 0.f &&
                   m_contrast <= 2.f && m_saturation >= 0.f && m_saturation <= 2.f;
        }
    };

#ifdef _DEBUG
    struct GpuTimings
    {
        bool m_valid = false;
        float m_frameMs = 0;
        float m_uploadMs = 0;
        float m_cullMs = 0;
        float m_shadowMs = 0;
        float m_sceneMs = 0;
        float m_lightingMs = 0;
        float m_postMs = 0;
        float m_bloomMs = 0;
        float m_compositeMs = 0;
    };

#endif
    struct DisplayInfo
    {
#ifdef _DEBUG
        GpuTimings m_timings;
#endif
        bool m_mipmaps = false;
        float m_maxAnisotropy = 1.f;
        ui4 m_traceSamples = 0;
#ifdef _DEBUG
        ui4 m_pipelineCount = 0;
        ui4 m_instanceBatches = 0;
        ui8 m_instances = 0;
        ui8 m_visibleInstances = 0;
        ui8 m_shadowInstances = 0;
        ui4 m_cacheBytes = 0;
#endif
        PresentMode m_presentMode = PresentMode::Fifo;
        ui4 m_samples = 1;
        ui4 m_supportedSampleMask = 1;
        ui4 m_outputWidth = 0;
        ui4 m_outputHeight = 0;
        ui4 m_sceneWidth = 0;
        ui4 m_sceneHeight = 0;
        ui4 m_imageCount = 0;

        constexpr ui4 SelectSampleCount(ui4 requested) const noexcept
        {
            for (ui4 count = 8; count > 1; count /= 2)
            {
                if (count <= requested && (m_supportedSampleMask & count))
                {
                    return count;
                }
            }

            return 1;
        }
    };
}
