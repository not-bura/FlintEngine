#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Text.h"

#include "GraphicsControls.h"
#include <algorithm>
#include <cstdio>

namespace FlintEngine::Presentation
{
    void ChangeGraphicsSettings(RenderContext& context, WPARAM key)
    {
        auto _settings = context.GetSettings();
        switch (key)
        {
        case VK_OEM_COMMA:
            _settings.forward.depthPrepass = !_settings.forward.depthPrepass;
            break;
        case 'N':
            _settings.anisotropy = !_settings.anisotropy;
            break;
#ifdef _DEBUG
        case 'P':
            _settings.gpuTiming = !_settings.gpuTiming;
            break;
        case 'V':
            _settings.debugView = _settings.debugView == DebugView::Shadow
                                      ? DebugView::Shaded
                                      : static_cast<DebugView>(ui4(_settings.debugView) + 1);
            break;
#endif
        case 'C':
            _settings.frustumCulling = !_settings.frustumCulling;
            break;
        case 'H':
            _settings.toneMapping = _settings.toneMapping == ToneMapping::None       ? ToneMapping::Reinhard
                                    : _settings.toneMapping == ToneMapping::Reinhard ? ToneMapping::ACESFit
                                                                                     : ToneMapping::None;
            break;
        case 'B':
            _settings.bloomStrength = _settings.bloomStrength == 0.f ? 0.6f : 0.f;
            break;
        case VK_PRIOR:
        case VK_NEXT:
            _settings.exposureEV = FlintStd::clamp(_settings.exposureEV + (key == VK_PRIOR ? 0.5f : -0.5f), -10.f, 10.f);
            break;
        case VK_F1:
            _settings.renderScale = _settings.renderScale == 1.f    ? 0.5f
                                    : _settings.renderScale == 0.5f ? 1.5f
                                    : _settings.renderScale == 1.5f ? 2.f
                                                                    : 1.f;
            break;
        case VK_F2:
            _settings.filter = _settings.filter == ScaleFilter::Linear ? ScaleFilter::Nearest : ScaleFilter::Linear;
            break;
        case VK_F3:
            _settings.presentMode = _settings.presentMode == PresentMode::Fifo      ? PresentMode::Mailbox
                                    : _settings.presentMode == PresentMode::Mailbox ? PresentMode::Immediate
                                                                                    : PresentMode::Fifo;
            break;
        case VK_F4:
            _settings.brightness = _settings.brightness == 1.f ? 0.75f : 1.f;
            break;
        case VK_F9:
            _settings.shadowResolution = _settings.shadowResolution == 0      ? 512
                                         : _settings.shadowResolution == 2048 ? 0
                                                                              : _settings.shadowResolution * 2;
            break;
        case VK_F8:
            _settings.path =
                _settings.path == RenderingPath::Forward ? RenderingPath::Deferred : RenderingPath::Forward;
            break;
        case VK_F7:
            if (_settings.streaming.residentBytes == (64ull << 20))
            {
                _settings.streaming = { 8ull << 20, 512ull << 10, 4, 4.f, 0.5f };
            }
            else if (_settings.streaming.residentBytes == (8ull << 20))
            {
                _settings.streaming = { 32ull << 20, 1ull << 20, 6, 2.f, 0.75f };
            }
            else
            {
                _settings.streaming = {};
            }
            break;
        case VK_F6:
            _settings.samples = _settings.samples == 8 ? 1 : _settings.samples * 2;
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
        const auto* _view = _views[ui4(settings.debugView)];
        const auto* _path = settings.path == RenderingPath::Deferred ? "Deferred"
                            : settings.forward.depthPrepass          ? "Forward + Depth"
                                                                     : "Forward";
        const auto& _gpu = display.timings;
        char _title[320];
        if (settings.gpuTiming && _gpu.valid)
        {
            FlintStd::snprintf(
                _title, sizeof(_title),
                "FlintEngine Window | %s | %s | GPU %.3f ms | Upload %.3f | Cull %.3f | Shadow %.3f | Scene %.3f "
                "| Light %.3f | Post %.3f | Bloom %.3f | Composite %.3f | %llu / %llu visible",
                _path, _view, _gpu.frameMs, _gpu.uploadMs, _gpu.cullMs, _gpu.shadowMs, _gpu.sceneMs, _gpu.lightingMs,
                _gpu.postMs, _gpu.bloomMs, _gpu.compositeMs, display.visibleInstances, display.instances);
        }
        else
        {
            FlintStd::snprintf(_title, sizeof(_title), "FlintEngine Window | %s | %s%s", _path, _view,
                          settings.gpuTiming ? " | GPU timing unavailable" : "");
        }
        SetWindowTextA(window, _title);
    }

    void ShowGraphicsSettings(HWND window, const RenderContext& context)
    {
        const auto _settings = context.GetSettings();
        const auto _display = context.GetDisplayInfo();
        const char* _mode = _display.presentMode == PresentMode::Mailbox     ? "Mailbox"
                            : _display.presentMode == PresentMode::Immediate ? "Immediate"
                                                                             : "FIFO";
        const char* _filter = _settings.filter == ScaleFilter::Linear ? "Linear" : "Nearest";
        const char* _fallback = _display.presentMode == _settings.presentMode ? "" : " (fallback)";
        const char* _sampleFallback = _display.samples == _settings.samples ? "" : " (fallback)";
        const char* _tone = _settings.toneMapping == ToneMapping::None       ? "None"
                            : _settings.toneMapping == ToneMapping::Reinhard ? "Reinhard"
                                                                             : "ACES Fit";
        char _title[256];
        FlintStd::snprintf(_title, sizeof(_title),
                      "FlintEngine Window | %s | %s | %+.1f EV | Bloom %.1f | Shadow %u | %u PSOs | cache %u B | Scene "
                      "%ux%u -> %ux%u | MSAA %ux%s | %s | %s%s | "
                      "Brightness %.0f%% | AF %.0fx",
                      _settings.path == RenderingPath::Forward ? "Forward" : "Deferred", _tone, _settings.exposureEV,
                      _settings.bloomStrength, _settings.shadowResolution, _display.pipelineCount, _display.cacheBytes,
                      _display.sceneWidth, _display.sceneHeight, _display.outputWidth, _display.outputHeight,
                      _display.samples, _sampleFallback, _filter, _mode, _fallback, _settings.brightness * 100.f,
                      _settings.anisotropy ? _display.maxAnisotropy : 1.f);
        SetWindowTextA(window, _title);
    }
#endif
}
