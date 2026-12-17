#include "SampleControls.h"
#include <algorithm>
#include <cstdio>

namespace FlintEngine::Samples
{
    void ChangeGraphicsSettings(RenderContext& context, WPARAM key)
    {
        auto _settings = context.GetSettings();
        switch (key)
        {
        case VK_OEM_COMMA:
            _settings.m_forward.m_depthPrepass = !_settings.m_forward.m_depthPrepass;
            break;
        case 'N':
            _settings.m_anisotropy = !_settings.m_anisotropy;
            break;
#ifdef _DEBUG
        case 'P':
            _settings.m_gpuTiming = !_settings.m_gpuTiming;
            break;
        case 'V':
            _settings.m_debugView = _settings.m_debugView == DebugView::Shadow
                                        ? DebugView::Shaded
                                        : static_cast<DebugView>(ui4(_settings.m_debugView) + 1);
            break;
#endif
        case 'C':
            _settings.m_frustumCulling = !_settings.m_frustumCulling;
            break;
        case 'H':
            _settings.m_toneMapping = _settings.m_toneMapping == ToneMapping::None       ? ToneMapping::Reinhard
                                      : _settings.m_toneMapping == ToneMapping::Reinhard ? ToneMapping::ACESFit
                                                                                         : ToneMapping::None;
            break;
        case 'B':
            _settings.m_bloomStrength = _settings.m_bloomStrength == 0.f ? 0.6f : 0.f;
            break;
        case VK_PRIOR:
        case VK_NEXT:
            _settings.m_exposureEV = std::clamp(_settings.m_exposureEV + (key == VK_PRIOR ? 0.5f : -0.5f), -10.f, 10.f);
            break;
        case VK_F1:
            _settings.m_renderScale = _settings.m_renderScale == 1.f    ? 0.5f
                                      : _settings.m_renderScale == 0.5f ? 1.5f
                                      : _settings.m_renderScale == 1.5f ? 2.f
                                                                        : 1.f;
            break;
        case VK_F2:
            _settings.m_filter = _settings.m_filter == ScaleFilter::Linear ? ScaleFilter::Nearest : ScaleFilter::Linear;
            break;
        case VK_F3:
            _settings.m_presentMode = _settings.m_presentMode == PresentMode::Fifo      ? PresentMode::Mailbox
                                      : _settings.m_presentMode == PresentMode::Mailbox ? PresentMode::Immediate
                                                                                        : PresentMode::Fifo;
            break;
        case VK_F4:
            _settings.m_brightness = _settings.m_brightness == 1.f ? 0.75f : 1.f;
            break;
        case VK_F9:
            _settings.m_shadowResolution = _settings.m_shadowResolution == 0      ? 512
                                           : _settings.m_shadowResolution == 2048 ? 0
                                                                                  : _settings.m_shadowResolution * 2;
            break;
        case VK_F8:
            _settings.m_path =
                _settings.m_path == RenderingPath::Forward ? RenderingPath::Deferred : RenderingPath::Forward;
            break;
        case VK_F7:
            if (_settings.m_streaming.m_residentBytes == (64ull << 20))
            {
                _settings.m_streaming = { 8ull << 20, 512ull << 10, 4, 4.f, 0.5f };
            }
            else if (_settings.m_streaming.m_residentBytes == (8ull << 20))
            {
                _settings.m_streaming = { 32ull << 20, 1ull << 20, 6, 2.f, 0.75f };
            }
            else
            {
                _settings.m_streaming = {};
            }
            break;
        case VK_F6:
            _settings.m_samples = _settings.m_samples == 8 ? 1 : _settings.m_samples * 2;
            break;
        case VK_F5:
            _settings = {};
            break;
        }

        context.SetSettings(_settings);
    }

#ifdef _DEBUG
    void ShowDiagnostics(HWND window, const GraphicsSettings& settings, const DisplayInfo& display)
    {
        constexpr const char* _views[]{ "Shaded",   "Albedo",    "View normals",  "Roughness",
                                        "Metallic", "Log depth", "Sun visibility" };
        const auto* _view = _views[ui4(settings.m_debugView)];
        const auto* _path = settings.m_path == RenderingPath::Deferred ? "Deferred"
                            : settings.m_forward.m_depthPrepass        ? "Forward + Depth"
                                                                       : "Forward";
        const auto& _gpu = display.m_timings;
        char _title[320];
        if (settings.m_gpuTiming && _gpu.m_valid)
        {
            std::snprintf(
                _title, sizeof(_title),
                "FlintEngine Window | %s | %s | GPU %.3f ms | Upload %.3f | Cull %.3f | Shadow %.3f | Scene %.3f "
                "| Light %.3f | Post %.3f | Bloom %.3f | Composite %.3f | %llu / %llu visible",
                _path, _view, _gpu.m_frameMs, _gpu.m_uploadMs, _gpu.m_cullMs, _gpu.m_shadowMs, _gpu.m_sceneMs,
                _gpu.m_lightingMs, _gpu.m_postMs, _gpu.m_bloomMs, _gpu.m_compositeMs, display.m_visibleInstances,
                display.m_instances);
        }
        else
        {
            std::snprintf(_title, sizeof(_title), "FlintEngine Window | %s | %s%s", _path, _view,
                          settings.m_gpuTiming ? " | GPU timing unavailable" : "");
        }
        SetWindowTextA(window, _title);
    }

    void ShowGraphicsSettings(HWND window, const RenderContext& context)
    {
        const auto _settings = context.GetSettings();
        const auto _display = context.GetDisplayInfo();
        const char* _mode = _display.m_presentMode == PresentMode::Mailbox     ? "Mailbox"
                            : _display.m_presentMode == PresentMode::Immediate ? "Immediate"
                                                                               : "FIFO";
        const char* _filter = _settings.m_filter == ScaleFilter::Linear ? "Linear" : "Nearest";
        const char* _fallback = _display.m_presentMode == _settings.m_presentMode ? "" : " (fallback)";
        const char* _sampleFallback = _display.m_samples == _settings.m_samples ? "" : " (fallback)";
        const char* _tone = _settings.m_toneMapping == ToneMapping::None       ? "None"
                            : _settings.m_toneMapping == ToneMapping::Reinhard ? "Reinhard"
                                                                               : "ACES Fit";
        char _title[256];
        std::snprintf(_title, sizeof(_title),
                      "FlintEngine Window | %s | %s | %+.1f EV | Bloom %.1f | Shadow %u | %u PSOs | cache %u B | Scene "
                      "%ux%u -> %ux%u | MSAA %ux%s | %s | %s%s | "
                      "Brightness %.0f%% | AF %.0fx",
                      _settings.m_path == RenderingPath::Forward ? "Forward" : "Deferred", _tone,
                      _settings.m_exposureEV, _settings.m_bloomStrength, _settings.m_shadowResolution,
                      _display.m_pipelineCount, _display.m_cacheBytes, _display.m_sceneWidth, _display.m_sceneHeight,
                      _display.m_outputWidth, _display.m_outputHeight, _display.m_samples, _sampleFallback, _filter,
                      _mode, _fallback, _settings.m_brightness * 100.f,
                      _settings.m_anisotropy ? _display.m_maxAnisotropy : 1.f);
        SetWindowTextA(window, _title);
    }
#endif
}
