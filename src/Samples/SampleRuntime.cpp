#include "Runtime/Scene2D.h"
#include "SampleRuntime.h"
#include "CornellSample.h"
#include "MeshSamples.h"
#include "SampleControls.h"
#include "Shapes2D.h"
#include "StudioSample.h"
#include "TerrainDemo.h"
#include <numbers>
#include <optional>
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

struct SampleRuntime::Impl
{
    HWND m_handle;
    bool m_embedded;
    bool m_interactive = false;
    int m_mode;
    SceneView m_project;
    std::optional<Runtime::Scene2D> m_scene2D;
    std::optional<std::array<float, 5>> m_cameraPose;
    RenderContext m_context;
    MeshSamples m_meshes{ m_context };
    bool m_points = false, m_boost = false, m_aligned = false;
    Simulation m_local;
    const Simulation& m_world;
    size m_consumed = 0;
    POINT m_lastMouse{};
    FlyCamera m_cubeCamera, m_terrainCamera, m_studioCamera;
    TraceScene m_trace;
    const FlyCamera m_traceStart{ m_trace.camera };
    FlyCamera m_traceCamera = m_traceStart;
    const FlyCamera m_cityStart{ { 0, 6, -12, 0, 0.35f } };
    FlyCamera m_cityCamera = m_cityStart;
    std::unique_ptr<StreamingScene> m_terrain;
    CompositeEffect m_effect = CompositeEffect::Copy;
#ifdef _DEBUG
    ui8 m_lastTitle = 0;
    bool m_updateTitle = true;
#endif
    RenderPipeline::Pass2D m_cursor = [this](Renderer2D& draw)
    {
        if (m_interactive && m_mode != 10)
        {
            DrawCursor(m_handle, draw);
        }
    };
    bool HasShapes() const
    {
        return m_mode == 2 || m_mode == 4 || m_mode == 10;
    }

    const Runtime::Scene2D& Shapes()
    {
        if (!m_scene2D)
        {
            m_scene2D.emplace();
            m_scene2D->Sync(m_project.Objects(), m_project.transforms);
        }
        return *m_scene2D;
    }

    RenderPipeline::Pass2D m_shapes = [this](Renderer2D& draw)
    {
        if (HasShapes())
        {
            RECT _area{};
            GetClientRect(m_handle, &_area);
            Shapes().Draw(draw, _area.right, _area.bottom);
        }
        else
        {
            DrawScene(draw);
        }
    };
    RenderPipeline m_pipeline = RenderPipeline({ m_shapes }, { m_cursor });
    RenderPipeline m_preview = RenderPipeline({}, { m_cursor });
    RenderPipeline m_mixed = RenderPipeline({ m_shapes }, { m_cursor });
    RenderPipeline m_tracePass{}, m_cityPass{}, m_terrainPass{};
    RenderPipeline* m_active = &m_pipeline;
    RenderPipeline::Pass3D m_setLights = [this](Renderer3D& draw)
    {
        auto& _lights = draw.lighting;
        _lights.sunIntensity = m_boost ? 8.f : 1.f;
        _lights.count = m_points ? 2u : 0u;
        _lights.points[0] = { { -2, 1, 3 }, 5, { 1, 0.15f, 0.05f }, 1.5f };
        _lights.points[1] = { { 2, 0, 3 }, 5, { 0.1f, 0.4f, 1 }, 2.f };
    };

    StudioSample m_sample{ m_context, m_studioCamera.view, m_setLights,
                           m_mode == 8 || m_mode == 9 ? &m_project : nullptr };
    RenderPipeline& m_studio = m_sample.pipeline;

    const SceneView* Objects(int first, int last = 0) const
    {
        if (m_mode == first || (last && m_mode == last))
        {
            return &m_project;
        }
        return {};
    }

    static int Mode(const std::vector<SceneObject>& objects, bool embedded)
    {
        const int _value = SampleMode(objects);
        return embedded && !_value ? 3 : _value;
    }

    Impl(HWND window, const Runtime::SceneObjects& source, bool embedded, const Simulation* simulation)
        : m_handle(window)
        , m_embedded(embedded)
        , m_mode(Mode(source.Read(), embedded))
        , m_project{ source }
        , m_context(window)
        , m_world(simulation ? *simulation : m_local)
    {
        m_project.transforms.Update(source.Read());
        const auto _drawCube = [this](Renderer3D& draw)
        {
            m_setLights(draw);
            m_meshes.Preview(draw, m_cubeCamera.view, m_world.aligned ? 0.f : float(m_world.elapsed), Objects(3, 4));
        };
        m_preview.SetOpaquePass(_drawCube);
        m_mixed.SetOpaquePass(_drawCube);
        m_cityPass.SetOpaquePass(
            [this](Renderer3D& draw)
            {
                m_setLights(draw);
                m_meshes.City(draw, m_cityCamera.view, Objects(6));
            });
        m_terrainPass.SetOpaquePass(
            [this](Renderer3D& draw)
            {
                m_setLights(draw);
                DrawTerrain(m_context, m_terrain, draw, m_terrainCamera.view, m_terrainCamera.manual,
                            float(m_world.distance), Objects(5));
            });
        if (m_mode >= 3 && m_mode <= 9)
        {
            MSG _select{};
            _select.message = WM_KEYDOWN;
            _select.wParam = '0' + m_mode;
            Message(_select);
            ApplyCamera();
        }
    }

    void ApplyCamera()
    {
        auto& _camera = m_mode >= 8   ? m_studioCamera
                        : m_mode == 7 ? m_traceCamera
                        : m_mode == 6 ? m_cityCamera
                        : m_mode == 5 ? m_terrainCamera
                                      : m_cubeCamera;
        bool _cameraFound = false;
        for (size i = 0; i < m_project.Objects().size(); ++i)
        {
            const auto& _object = m_project.Objects()[i];
            if (!_object.Has("Camera") && !_object.Has("Glass Sphere"))
            {
                continue;
            }
            const auto _t = m_project.Pose(i);
            if (!_cameraFound && _object.Has("Camera"))
            {
                _cameraFound = true;
                const std::array _pose{ _t.position.X, _t.position.Y, _t.position.Z, _t.rotation.X, _t.rotation.Y };
                if (m_cameraPose == _pose)
                {
                    continue;
                }
                m_cameraPose = _pose;
                constexpr float _rad = std::numbers::pi_v<float> / 180;
                _camera.view = { _t.position.X,        _t.position.Y,        _t.position.Z,
                                 _t.rotation.Y * _rad, _t.rotation.X * _rad, _camera.view.verticalFov };
                _camera.manual = m_mode == 5 && (_t.position.X != 0 || _t.position.Y != 4 || _t.position.Z != 0 ||
                                                 _t.rotation.X != 27.502f || _t.rotation.Y != 0);
            }
            else if (_object.Has("Glass Sphere"))
            {
                m_trace.sphereX = _t.position.X;
                m_trace.sphereZ = _t.position.Z;
                m_trace.radius = _t.scale.X / 2;
                if (!m_trace.IsValid())
                {
                    throw std::runtime_error("Sphere must fit inside the Cornell box");
                }
            }
        }
    }

    FlyCamera& ActiveCamera()
    {
        return m_active == &m_studio        ? m_studioCamera
               : m_active == &m_tracePass   ? m_traceCamera
               : m_active == &m_cityPass    ? m_cityCamera
               : m_active == &m_terrainPass ? m_terrainCamera
                                            : m_cubeCamera;
    }

    bool Message(const MSG& message)
    {
        if (message.message == WM_RBUTTONUP && GetCapture() == m_handle)
        {
            ReleaseCapture();
        }

        if (m_active != &m_pipeline)
        {
            auto& _camera = ActiveCamera();
            auto& _view = _camera.view;
            const POINT _mouse{ short(LOWORD(message.lParam)), short(HIWORD(message.lParam)) };
            if (message.message == WM_RBUTTONDOWN)
            {
                SetCapture(m_handle);
                m_lastMouse = _mouse;
            }
            else if (message.message == WM_MOUSEMOVE && GetCapture() == m_handle && (message.wParam & MK_RBUTTON))
            {
                _camera.manual = true;
                _view.yaw += (_mouse.x - m_lastMouse.x) * 0.004f;
                _view.pitch = std::clamp(_view.pitch + (_mouse.y - m_lastMouse.y) * 0.004f, -1.55f, 1.55f);
                m_lastMouse = _mouse;
            }
            else if (message.message == WM_MOUSEWHEEL)
            {
                _view.verticalFov = std::clamp(
                    _view.verticalFov - GET_WHEEL_DELTA_WPARAM(message.wParam) * (0.08f / WHEEL_DELTA), 0.35f, 2.1f);
            }
            else if (message.message == WM_KEYDOWN && message.wParam == 'R')
            {
                _camera = m_active == &m_tracePass ? m_traceStart : m_active == &m_cityPass ? m_cityStart : FlyCamera{};
            }
        }

#ifdef _DEBUG
        if (message.message == WM_KEYDOWN && message.wParam == VK_F11 && !(message.lParam & (1 << 30)))
        {
            const auto _display = m_context.GetDisplayInfo();
            const auto _settings = m_context.GetSettings();
            const auto _report = _settings.debugView == DebugView::Shaded
                                     ? m_active->Graph().Describe(_settings.path == RenderingPath::Deferred,
                                                                  _display.sceneWidth, _display.sceneHeight)
                                     : "Post processing is bypassed in debug views.";
            MessageBoxA(m_handle, _report.c_str(), "FlintEngine Render Graph", MB_OK);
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
            ChangeGraphicsSettings(m_context, message.wParam);
#ifdef _DEBUG
            m_updateTitle = true;
#endif
        }
        else if (message.message == WM_KEYDOWN && (message.wParam == '8' || message.wParam == '9'))
        {
            m_active = &m_studio;
            m_sample.SetShading(message.wParam == '8' ? ShadingModel::PBR : ShadingModel::Toon);
#ifdef _DEBUG
            m_updateTitle = true;
#endif
        }
        else if (m_active == &m_studio && message.message == WM_KEYDOWN && !(message.lParam & (1 << 30)) &&
                 m_sample.HandleKey(ui4(message.wParam)))
        {
            return true;
        }
        else if (message.message == WM_KEYDOWN && message.wParam == '7')
        {
            m_active = &m_tracePass;
#ifdef _DEBUG
            m_updateTitle = true;
#endif
        }
        else if (m_active == &m_tracePass && message.message == WM_KEYDOWN && !(message.lParam & (1 << 30)) &&
                 HandleCornellKey(m_trace, ui4(message.wParam)))
        {
#ifdef _DEBUG
            m_updateTitle = true;
#endif
            return true;
        }
        else if (message.message == WM_KEYDOWN && message.wParam == 'K' && !(message.lParam & (1 << 30)))
        {
            m_meshes.ToggleGlass();
        }
        else if (message.message == WM_KEYDOWN && message.wParam == 'J' && !(message.lParam & (1 << 30)))
        {
            m_boost = !m_boost;
        }
        else if (message.message == WM_KEYDOWN && message.wParam == 'L' && !(message.lParam & (1 << 30)))
        {
            m_points = !m_points;
        }
        else if (message.message == WM_KEYDOWN && message.wParam == 'M' && !(message.lParam & (1 << 30)))
        {
            m_meshes.CycleMaterial();
        }
        else if (message.message == WM_KEYDOWN && message.wParam == 'T' && !(message.lParam & (1 << 30)))
        {
            m_meshes.CycleTexture();
        }
        else if (message.message == WM_KEYDOWN && message.wParam == '6')
        {
            m_active = &m_cityPass;
#ifdef _DEBUG
            m_updateTitle = true;
#endif
        }
        else if (message.message == WM_KEYDOWN && message.wParam == '5')
        {
            m_active = &m_terrainPass;
#ifdef _DEBUG
            m_updateTitle = true;
#endif
        }
        else if (message.message == WM_KEYDOWN && message.wParam == '4')
        {
            m_active = &m_mixed;
        }
        else if (message.message == WM_KEYDOWN && message.wParam == '3')
        {
            m_active = &m_preview;
        }
        else if (message.message == WM_KEYDOWN && message.wParam == '2')
        {
            m_active = &m_pipeline;
        }
        else if (message.wParam == VK_SPACE && (message.message == WM_KEYDOWN || message.message == WM_KEYUP))
        {
            m_aligned = message.message == WM_KEYDOWN;
        }
        else if (message.message == WM_KEYDOWN && message.wParam == 'G')
        {
            m_effect = CompositeEffect::Grayscale;
        }
        else if (message.message == WM_KEYUP && message.wParam == 'G')
        {
            m_effect = CompositeEffect::Copy;
        }

        return false;
    }

    bool Frame(float seconds, bool interactive)
    {
        while (m_consumed < m_world.commands.size())
        {
            Message({ m_handle, WM_KEYDOWN, m_world.commands[m_consumed++], 0 });
        }
        m_interactive = interactive;
        const float _seconds = seconds;
        if (GetFocus() != m_handle)
        {
            m_aligned = false;
            m_effect = CompositeEffect::Copy;
        }

        [[maybe_unused]] const auto _now = GetTickCount64();
        const bool _tracing = m_active == &m_tracePass;
        const bool _instanced = m_active == &m_cityPass;
        const bool _streaming = m_active == &m_terrainPass;
        if (!m_embedded)
        {
            m_local.aligned = m_aligned;
            m_local.elapsed += _seconds;
            if (_streaming && !m_terrainCamera.manual && !m_aligned && !IsIconic(m_handle))
            {
                m_local.distance += _seconds;
            }
        }
        if (interactive && m_active != &m_pipeline && GetFocus() == m_handle && !IsIconic(m_handle))
        {
            ActiveCamera().Update(_tracing ? _seconds * 0.28f : _seconds);
        }

#ifdef _DEBUG
        const auto _graphics = m_context.GetSettings();
        const bool _diagnostics =
            _graphics.gpuTiming || (m_active != &m_pipeline && _graphics.debugView != DebugView::Shaded);
        if (!_tracing && !_diagnostics && !_streaming && !_instanced && m_lastTitle)
        {
            m_lastTitle = 0;
            m_updateTitle = true;
        }

        const auto _before = m_context.GetDisplayInfo();
#endif
        m_trace.camera = m_traceCamera.view;
        const bool _rendered =
            m_active->Render(m_context, { 0.06f, 0.08f, 0.14f, 1 }, m_effect, _tracing ? &m_trace : nullptr);

#ifdef _DEBUG
        if (_rendered && !m_embedded)
        {
            const auto _after = m_context.GetDisplayInfo();
            if (_tracing)
            {
                if (m_updateTitle || _now - m_lastTitle >= 200)
                {
                    ShowCornell(m_handle, m_trace, _after, _graphics.exposureEV);
                    m_lastTitle = _now;
                    m_updateTitle = false;
                }
            }
            else if (_diagnostics)
            {
                if (m_updateTitle || _now - m_lastTitle >= 250)
                {
                    ShowDiagnostics(m_handle, _graphics, _after);
                    m_lastTitle = _now;
                    m_updateTitle = false;
                }
            }
            else if (_instanced && (m_updateTitle || _now - m_lastTitle >= 250))
            {
                const auto _settings = m_context.GetSettings();
                char _title[256];
                std::snprintf(
                    _title, sizeof(_title),
                    "FlintEngine Window | %s | GPU culling %s | %llu / %llu visible | %llu shadow | batches %u",
                    _settings.path == RenderingPath::Forward ? "Forward" : "Deferred",
                    _settings.frustumCulling ? "on" : "off", _after.visibleInstances, _after.instances,
                    _after.shadowInstances, _after.instanceBatches);
                SetWindowTextA(m_handle, _title);
                m_lastTitle = _now;
                m_updateTitle = false;
            }
            else if (_streaming && (m_updateTitle || _now - m_lastTitle >= 300))
            {
                const auto _stats = m_terrain->GetStats();
                const auto _budget = m_context.GetSettings().streaming.residentBytes;
                char _title[320];
                std::snprintf(_title, sizeof(_title),
                              "FlintEngine Window | %s | %u tested / %u visible / %u culled | %llu tris | %u tex | "
                              "%u proxy | "
                              "%.1f/%llu MiB | %llu KiB | %u pending | %u evicted | %u failed | AF %.0fx",
                              m_context.GetSettings().path == RenderingPath::Forward ? "Forward" : "Deferred",
                              _stats.tested, _stats.visible, _stats.culled, _stats.triangles, _stats.textured,
                              _stats.proxies, double(_stats.residentBytes) / (1 << 20), _budget >> 20,
                              _stats.uploadBytes >> 10, _stats.pending, _stats.evicted, _stats.failed,
                              m_context.GetSettings().anisotropy ? _after.maxAnisotropy : 1.f);
                SetWindowTextA(m_handle, _title);
                m_lastTitle = _now;
                m_updateTitle = false;
            }
            else if (m_updateTitle || _before.outputWidth != _after.outputWidth ||
                     _before.outputHeight != _after.outputHeight)
            {
                ShowGraphicsSettings(m_handle, m_context);
                m_updateTitle = false;
            }
        }
#endif

        return _rendered;
    }
};

SampleRuntime::SampleRuntime(HWND window, const Runtime::SceneObjects& source, bool embedded,
                             const Simulation* simulation)
    : m_impl(std::make_unique<Impl>(window, source, embedded, simulation))
{
}

SampleRuntime::~SampleRuntime() = default;

bool SampleRuntime::Message(const MSG& message)
{
    return m_impl->Message(message);
}

void SampleRuntime::Navigate(float seconds)
{
    if (m_impl->m_active != &m_impl->m_pipeline)
    {
        m_impl->ActiveCamera().Update(m_impl->m_mode == 7 ? seconds * 0.28f : seconds);
    }
}

bool SampleRuntime::Frame(float seconds, bool interactive)
{
    return m_impl->Frame(seconds, interactive);
}

bool SampleRuntime::Update(const Runtime::SceneObjects& source)
{
    const auto& _objects = source.Read();
    if (Impl::Mode(_objects, m_impl->m_embedded) != m_impl->m_mode || &source != &m_impl->m_project.source)
    {
        return false;
    }
    m_impl->m_project.transforms.Update(_objects);
    if (m_impl->m_scene2D)
    {
        m_impl->m_scene2D->Sync(_objects, m_impl->m_project.transforms);
    }
    m_impl->ApplyCamera();
    return true;
}

size SampleRuntime::Pick(si4 x, si4 y) const
{
    const auto& _state = *m_impl;
    const auto& _objects = _state.m_project.Objects();
    RECT _area{};
    GetClientRect(_state.m_handle, &_area);
    const float _fit = (std::min)(_area.right / 960.f, _area.bottom / 540.f);
    if (_fit <= 0)
    {
        return _objects.size();
    }
    const float _px = x - _area.right * 0.5f;
    const float _py = _area.bottom * 0.5f - y;
    const auto _hit = _state.HasShapes() ? m_impl->Shapes().Pick(x, y, _area.right, _area.bottom) : std::nullopt;
    if (_state.m_mode == 2 || _state.m_mode == 10)
    {
        return _hit.value_or(_objects.size());
    }
    const auto& _camera = _state.m_mode == 7   ? _state.m_traceCamera.view
                          : _state.m_mode >= 8 ? _state.m_studioCamera.view
                                               : _state.m_cubeCamera.view;
    const float _focal = _area.bottom * 0.5f / std::tan(_camera.verticalFov * 0.5f);
    size _fallback = _objects.size();
    for (size i = _objects.size(); i > 0; --i)
    {
        if (_hit && *_hit == i - 1)
        {
            return *_hit;
        }
        const auto& _object = _objects[i - 1];
        if (_object.Has("Terrain") || _object.Has("City") || _object.Has("Cornell Room"))
        {
            _fallback = i - 1;
        }
        if (_object.Has("Cube") || _object.Has("Mesh Renderer") || _object.Has("Torus") ||
            _object.Has("Cylinder") || _object.Has("Tetrahedron") || _object.Has("Glass Sphere") || _object.Has("Floor"))
        {
            const auto _t = _state.m_project.Pose(i - 1);
            const auto _point = _camera.View().TransformPoint(_t.position);
            if (_point.Z > 0)
            {
                const float _scale = _focal / _point.Z;
                if (std::abs(_px - _point.X * _scale) <= std::abs(_t.scale.X) * _scale * 0.5f &&
                    std::abs(_py - _point.Y * _scale) <= std::abs(_t.scale.Y) * _scale * 0.5f)
                {
                    return i - 1;
                }
            }
            continue;
        }
    }
    return _fallback;
}

bool SampleRuntime::ContinuousPreview() const
{
    return m_impl->m_mode == 5 || m_impl->m_mode == 7;
}

namespace FlintEngine::Runtime
{
    std::unique_ptr<Viewport> CreateViewport(HWND window, const SceneObjects& source,
                                             bool embedded, const Simulation* simulation)
    {
        return std::make_unique<Samples::SampleRuntime>(window, source, embedded, simulation);
    }

    bool HandleInput(Simulation& world, const MSG& message)
    {
        const auto _key = message.wParam;
        if (message.message == WM_KILLFOCUS || _key == VK_SPACE)
        {
            world.aligned = message.message == WM_KEYDOWN;
            return true;
        }
        if ((_key >= '0' && _key <= '9') || _key == VK_OEM_PERIOD ||
            (_key < 128 && std::string_view("MUIOFXZYKJLT").find(char(_key)) != std::string_view::npos))
        {
            if (message.message == WM_KEYDOWN && !(message.lParam & (1LL << 30)))
            {
                world.commands.push_back(static_cast<ui4>(_key));
            }
            return true;
        }
        return false;
    }
}
