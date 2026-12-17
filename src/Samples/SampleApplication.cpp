#include "Presentation/Application.h"
#include "Presentation/GUI.h"
#include "CornellSample.h"
#include "MeshSamples.h"
#include "SampleControls.h"
#include "Shapes2D.h"
#include "StudioSample.h"
#include "TerrainDemo.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

using namespace FlintEngine;
using namespace FlintEngine::Samples;

struct FlyCamera
{
    Camera3D view;
    bool manual = false;

    void Update(float seconds)
    {
        const auto _held = [](int key) { return (GetAsyncKeyState(key) & 0x8000) != 0; };
        const float _turn = float(_held(VK_RIGHT) - _held(VK_LEFT));
        const float _tilt = float(_held(VK_DOWN) - _held(VK_UP));
        const float _right = float(_held('D') - _held('A'));
        const float _up = float(_held('E') - _held('Q'));
        const float _forward = float(_held('W') - _held('S'));
        const float _length = std::sqrt(_right * _right + _up * _up + _forward * _forward);
        if (_turn || _tilt || _length)
        {
            manual = true;
            view.yaw += _turn * seconds * 1.6f;
            view.pitch = std::clamp(view.pitch + _tilt * seconds * 1.6f, -1.55f, 1.55f);
        }
        if (_length > 0)
        {
            const float _step = seconds * (_held(VK_SHIFT) ? 12.f : 3.f) / _length;
            view.Move(_right * _step, _up * _step, _forward * _step);
        }
    }
};

int FlintEngine::RunApplication(Window& window)
{
    try
    {
        const auto _handle = window.NativeHandle();
        RenderContext _context(_handle);
        const auto _cursor = [_handle](Renderer2D& draw) { DrawCursor(_handle, draw); };
        RenderPipeline _pipeline({ DrawScene }, { _cursor });
        RenderPipeline _preview({}, { _cursor });
        RenderPipeline _mixed({ DrawScene }, { _cursor });
        bool _aligned = false;
        auto* _active = &_pipeline;
        const auto _start = GetTickCount64();
        MeshSamples _meshes(_context);
        bool _points = false;
        bool _boost = false;
        const auto _setLights = [&_points, &_boost](Renderer3D& draw)
        {
            auto& _lights = draw.lighting;
            _lights.sunIntensity = _boost ? 8.f : 1.f;
            _lights.count = _points ? 2u : 0u;
            _lights.points[0] = { { -2, 1, 3 }, 5, { 1, 0.15f, 0.05f }, 1.5f };
            _lights.points[1] = { { 2, 0, 3 }, 5, { 0.1f, 0.4f, 1 }, 2.f };
        };

        FlyCamera _cubeCamera;
        FlyCamera _terrainCamera;
        POINT _lastMouse{};
        const auto _drawCube = [&](Renderer3D& draw)
        {
            const float _angle = _aligned ? 0.f : float((GetTickCount64() - _start) * 0.001);
            _setLights(draw);
            _meshes.Preview(draw, _cubeCamera.view, _angle);
        };
        _preview.SetOpaquePass(_drawCube);
        _mixed.SetOpaquePass(_drawCube);

        RenderPipeline _tracePass{};
        FlyCamera _studioCamera;
        StudioSample _sample(_context, _studioCamera.view, _setLights);
        auto& _studio = _sample.pipeline;

        TraceScene _trace;
        const FlyCamera _traceStart{ _trace.camera };
        auto _traceCamera = _traceStart;

        RenderPipeline _cityPass{};
        const FlyCamera _cityStart{ { 0, 6, -12, 0, 0.35f } };
        auto _cityCamera = _cityStart;
        _cityPass.SetOpaquePass(
            [&](Renderer3D& draw)
            {
                _setLights(draw);
                _meshes.City(draw, _cityCamera.view);
            });

        RenderPipeline _terrainPass{};
        std::unique_ptr<StreamingScene> _terrain;
        float _distance = 0.f;
        auto _lastTick = GetTickCount64();
#ifdef _DEBUG
        ui8 _lastTitle = 0;
#endif
        _terrainPass.SetOpaquePass(
            [&](Renderer3D& draw)
            {
                _setLights(draw);
                DrawTerrain(_context, _terrain, draw, _terrainCamera.view, _terrainCamera.manual, _distance);
            });

        auto _effect = CompositeEffect::Copy;
#ifdef _DEBUG
        bool _updateTitle = true;
#endif

        const auto _onMessage = [&](const MSG& message)
        {
            if (message.message == WM_RBUTTONUP && GetCapture() == _handle)
            {
                ReleaseCapture();
            }

            if (_active != &_pipeline)
            {
                auto& _camera = _active == &_studio        ? _studioCamera
                                : _active == &_tracePass   ? _traceCamera
                                : _active == &_cityPass    ? _cityCamera
                                : _active == &_terrainPass ? _terrainCamera
                                                           : _cubeCamera;
                auto& _view = _camera.view;
                const POINT _mouse{ short(LOWORD(message.lParam)), short(HIWORD(message.lParam)) };
                if (message.message == WM_RBUTTONDOWN)
                {
                    SetCapture(_handle);
                    _lastMouse = _mouse;
                }
                else if (message.message == WM_MOUSEMOVE && GetCapture() == _handle && (message.wParam & MK_RBUTTON))
                {
                    _camera.manual = true;
                    _view.yaw += (_mouse.x - _lastMouse.x) * 0.004f;
                    _view.pitch = std::clamp(_view.pitch + (_mouse.y - _lastMouse.y) * 0.004f, -1.55f, 1.55f);
                    _lastMouse = _mouse;
                }
                else if (message.message == WM_MOUSEWHEEL)
                {
                    _view.verticalFov =
                        std::clamp(_view.verticalFov - GET_WHEEL_DELTA_WPARAM(message.wParam) * (0.08f / WHEEL_DELTA),
                                   0.35f, 2.1f);
                }
                else if (message.message == WM_KEYDOWN && message.wParam == 'R')
                {
                    _camera = _active == &_tracePass ? _traceStart : _active == &_cityPass ? _cityStart : FlyCamera{};
                }
            }

#ifdef _DEBUG
            if (message.message == WM_KEYDOWN && message.wParam == VK_F11 && !(message.lParam & (1 << 30)))
            {
                const auto _display = _context.GetDisplayInfo();
                const auto _settings = _context.GetSettings();
                const auto _report = _settings.debugView == DebugView::Shaded
                                         ? _active->Graph().Describe(_settings.path == RenderingPath::Deferred,
                                                                     _display.sceneWidth, _display.sceneHeight)
                                         : "Post processing is bypassed in debug views.";
                MessageBoxA(_handle, _report.c_str(), "FlintEngine Render Graph", MB_OK);
                return true;
            }
#endif

            if (message.message == WM_KEYDOWN &&
                ((message.wParam >= VK_F1 && message.wParam <= VK_F9) || message.wParam == 'B' ||
#ifdef _DEBUG
                 message.wParam == 'P' || message.wParam == 'V' ||
#endif
                 message.wParam == VK_OEM_COMMA || message.wParam == 'N' || message.wParam == 'C' ||
                 message.wParam == 'H' || message.wParam == VK_PRIOR || message.wParam == VK_NEXT) &&
                !(message.lParam & (1 << 30)))
            {
                ChangeGraphicsSettings(_context, message.wParam);
#ifdef _DEBUG
                _updateTitle = true;
#endif
            }
            else if (message.message == WM_KEYDOWN && (message.wParam == '8' || message.wParam == '9'))
            {
                _active = &_studio;
                _sample.SetShading(message.wParam == '8' ? ShadingModel::PBR : ShadingModel::Toon);
#ifdef _DEBUG
                _updateTitle = true;
#endif
            }
            else if (_active == &_studio && message.message == WM_KEYDOWN && !(message.lParam & (1 << 30)) &&
                     _sample.HandleKey(ui4(message.wParam)))
            {
                return true;
            }
            else if (message.message == WM_KEYDOWN && message.wParam == '7')
            {
                _active = &_tracePass;
#ifdef _DEBUG
                _updateTitle = true;
#endif
            }
            else if (_active == &_tracePass && message.message == WM_KEYDOWN && !(message.lParam & (1 << 30)) &&
                     HandleCornellKey(_trace, ui4(message.wParam)))
            {
#ifdef _DEBUG
                _updateTitle = true;
#endif
                return true;
            }
            else if (message.message == WM_KEYDOWN && message.wParam == 'K' && !(message.lParam & (1 << 30)))
            {
                _meshes.ToggleGlass();
            }
            else if (message.message == WM_KEYDOWN && message.wParam == 'J' && !(message.lParam & (1 << 30)))
            {
                _boost = !_boost;
            }
            else if (message.message == WM_KEYDOWN && message.wParam == 'L' && !(message.lParam & (1 << 30)))
            {
                _points = !_points;
            }
            else if (message.message == WM_KEYDOWN && message.wParam == 'M' && !(message.lParam & (1 << 30)))
            {
                _meshes.CycleMaterial();
            }
            else if (message.message == WM_KEYDOWN && message.wParam == 'T' && !(message.lParam & (1 << 30)))
            {
                _meshes.CycleTexture();
            }
            else if (message.message == WM_KEYDOWN && message.wParam == '6')
            {
                _active = &_cityPass;
#ifdef _DEBUG
                _updateTitle = true;
#endif
            }
            else if (message.message == WM_KEYDOWN && message.wParam == '5')
            {
                _active = &_terrainPass;
#ifdef _DEBUG
                _updateTitle = true;
#endif
            }
            else if (message.message == WM_KEYDOWN && message.wParam == '4')
            {
                _active = &_mixed;
            }
            else if (message.message == WM_KEYDOWN && message.wParam == '3')
            {
                _active = &_preview;
            }
            else if (message.message == WM_KEYDOWN && message.wParam == '2')
            {
                _active = &_pipeline;
            }
            else if (message.wParam == VK_SPACE && (message.message == WM_KEYDOWN || message.message == WM_KEYUP))
            {
                _aligned = message.message == WM_KEYDOWN;
            }
            else if (message.message == WM_KEYDOWN && message.wParam == 'G')
            {
                _effect = CompositeEffect::Grayscale;
            }
            else if (message.message == WM_KEYUP && message.wParam == 'G')
            {
                _effect = CompositeEffect::Copy;
            }

            return false;
        };

        const auto _onFrame = [&]
        {
            if (GetFocus() != _handle)
            {
                _aligned = false;
                _effect = CompositeEffect::Copy;
            }

            const auto _now = GetTickCount64();
            const bool _tracing = _active == &_tracePass;
            const bool _instanced = _active == &_cityPass;
            const bool _streaming = _active == &_terrainPass;
            const float _seconds = float((std::min)(ui8(_now - _lastTick), ui8(100))) * 0.001f;
            if (_active != &_pipeline && GetFocus() == _handle && !IsIconic(_handle))
            {
                if (_tracing)
                {
                    _traceCamera.Update(_seconds * 0.28f);
                }
                else
                {
                    auto& _camera = _active == &_studio ? _studioCamera
                                    : _instanced        ? _cityCamera
                                    : _streaming        ? _terrainCamera
                                                        : _cubeCamera;
                    _camera.Update(_seconds);
                }
            }
            if (_streaming && !_terrainCamera.manual && !_aligned && !IsIconic(_handle))
            {
                _distance += _seconds;
            }
            _lastTick = _now;

#ifdef _DEBUG
            const auto _graphics = _context.GetSettings();
            const bool _diagnostics =
                _graphics.gpuTiming || (_active != &_pipeline && _graphics.debugView != DebugView::Shaded);
            if (!_tracing && !_diagnostics && !_streaming && !_instanced && _lastTitle)
            {
                _lastTitle = 0;
                _updateTitle = true;
            }

            const auto _before = _context.GetDisplayInfo();
#endif
            _trace.camera = _traceCamera.view;
            [[maybe_unused]] const bool _rendered =
                _active->Render(_context, { 0.06f, 0.08f, 0.14f, 1 }, _effect, _tracing ? &_trace : nullptr);
#ifdef _DEBUG
            if (_rendered)
            {
                const auto _after = _context.GetDisplayInfo();
                if (_tracing)
                {
                    if (_updateTitle || _now - _lastTitle >= 200)
                    {
                        ShowCornell(_handle, _trace, _after, _graphics.exposureEV);
                        _lastTitle = _now;
                        _updateTitle = false;
                    }
                }
                else if (_diagnostics)
                {
                    if (_updateTitle || _now - _lastTitle >= 250)
                    {
                        ShowDiagnostics(_handle, _graphics, _after);
                        _lastTitle = _now;
                        _updateTitle = false;
                    }
                }
                else if (_instanced && (_updateTitle || _now - _lastTitle >= 250))
                {
                    const auto _settings = _context.GetSettings();
                    char _title[256];
                    std::snprintf(
                        _title, sizeof(_title),
                        "FlintEngine Window | %s | GPU culling %s | %llu / %llu visible | %llu shadow | batches %u",
                        _settings.path == RenderingPath::Forward ? "Forward" : "Deferred",
                        _settings.frustumCulling ? "on" : "off", _after.visibleInstances, _after.instances,
                        _after.shadowInstances, _after.instanceBatches);
                    SetWindowTextA(_handle, _title);
                    _lastTitle = _now;
                    _updateTitle = false;
                }
                else if (_streaming && (_updateTitle || _now - _lastTitle >= 300))
                {
                    const auto _stats = _terrain->GetStats();
                    const auto _budget = _context.GetSettings().streaming.residentBytes;
                    char _title[320];
                    std::snprintf(_title, sizeof(_title),
                                  "FlintEngine Window | %s | %u tested / %u visible / %u culled | %llu tris | %u tex | "
                                  "%u proxy | "
                                  "%.1f/%llu MiB | %llu KiB | %u pending | %u evicted | %u failed | AF %.0fx",
                                  _context.GetSettings().path == RenderingPath::Forward ? "Forward" : "Deferred",
                                  _stats.tested, _stats.visible, _stats.culled, _stats.triangles,
                                  _stats.textured, _stats.proxies, double(_stats.residentBytes) / (1 << 20),
                                  _budget >> 20, _stats.uploadBytes >> 10, _stats.pending, _stats.evicted,
                                  _stats.failed, _context.GetSettings().anisotropy ? _after.maxAnisotropy : 1.f);
                    SetWindowTextA(_handle, _title);
                    _lastTitle = _now;
                    _updateTitle = false;
                }
                else if (_updateTitle || _before.outputWidth != _after.outputWidth ||
                         _before.outputHeight != _after.outputHeight)
                {
                    ShowGraphicsSettings(_handle, _context);
                    _updateTitle = false;
                }
            }
#endif
        };

        return window.Run(_onMessage, _onFrame);
    }
    catch (const std::exception& error)
    {
        MessageBoxA(nullptr, error.what(), "FlintEngine Vulkan", MB_ICONERROR);
        return 1;
    }
}
