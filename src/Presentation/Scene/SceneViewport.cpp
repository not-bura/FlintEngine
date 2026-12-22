#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Filesystem.h"
#include "Domain/Std/Math.h"
#include "Domain/Std/Memory.h"
#include "Domain/Std/Text.h"
#include "Domain/Std/Values.h"

#include "Runtime/Scene2D.h"
#include "Infrastructure/IO/TextFile.h"
#include "SceneViewport.h"
#include "TraceControls.h"
#include "MeshPass.h"
#include "GraphicsControls.h"
#include "Cursor.h"
#include "SurfacePass.h"
#include "TerrainPass.h"
#include <numbers>
#include <optional>
#include <algorithm>
#include <cmath>
#include <cstdio>

using namespace FlintEngine;
using namespace FlintEngine::Presentation;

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
        const float _length = FlintStd::sqrt(_right * _right + _up * _up + _forward * _forward);
        if (_turn || _tilt || _length)
        {
            manual = true;
            view.yaw += _turn * seconds * 1.6f;
            view.pitch = FlintStd::clamp(view.pitch + _tilt * seconds * 1.6f, -1.55f, 1.55f);
        }
        if (_length > 0)
        {
            const float _step = seconds * (_held(VK_SHIFT) ? 12.f : 3.f) / _length;
            view.Move(_right * _step, _up * _step, _forward * _step);
        }
    }
};

struct SceneViewport::Impl
{
    HWND m_handle;
    bool m_embedded;
    bool m_interactive = false;
    Runtime::SceneProgram m_program;
    const bool m_shapesEnabled = m_program.Value("DrawShapes") != 0;
    const bool m_cursorEnabled = m_program.Value("ShowCursor") != 0;
    const bool m_meshEnabled = m_program.Value("DrawMeshes", m_program.Empty() ? 1.f : 0.f) != 0;
    const bool m_instances = m_program.Value("DrawInstances") != 0;
    const bool m_stream = m_program.Value("StreamTerrain") != 0;
    const bool m_tracing = m_program.Value("Trace") != 0;
    const bool m_surfaces = m_program.Value("DrawSurfaces") != 0;
    const bool m_spatial = m_meshEnabled || m_instances || m_stream || m_tracing || m_surfaces;
    const sf4 m_moveScale = m_program.Value("MoveScale", 1);
    Runtime::SceneProgram::Curve m_blue = m_program.Bind("BackgroundBlue", 0.14f);
    FlintEngine::List<Color01> m_palette;
    SceneView m_project;
    FlintStd::optional<Runtime::Scene2D> m_scene2D;
    FlintStd::optional<FlintEngine::Array<float, 5>> m_cameraPose;
    RenderContext m_context;
    FlintStd::optional<MeshPass> m_meshes;
    bool m_aligned = false;
    Lighting m_lighting;
    Runtime::SceneProgram::Callback m_update = m_program.BindContext("UpdateEntity");
    Runtime::SceneProgram::Callback m_key = m_program.BindContext("OnKey");
    FlintEngine::Array<sf4, 23> m_controls{};
    Simulation m_local;
    const Simulation& m_world;
    size m_consumed = 0;
    POINT m_lastMouse{};
    FlyCamera m_camera, m_start;
    TraceSettings m_trace;
    Runtime::SceneProgram::Callback m_parameters = m_program.BindContext("TraceParameters");
    FlintEngine::Array<sf4, 6> m_target{};
    FlintStd::unique_ptr<TerrainPass> m_terrain;
    FlintStd::unique_ptr<SurfacePass> m_surface;
    CompositeEffect m_effect = CompositeEffect::Copy;
#ifdef _DEBUG
    ui8 m_lastTitle = 0;
    bool m_updateTitle = true;
#endif
    RenderPipeline::Pass2D m_cursor = [this](Renderer2D& draw)
    {
        if (m_interactive && m_cursorEnabled)
        {
            DrawCursor(m_handle, draw);
        }
    };
    bool HasShapes() const
    {
        return m_shapesEnabled;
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
            Shapes().Draw(draw, _area.right, _area.bottom, m_palette);
        }
    };
    using PassList = FlintStd::initializer_list<RenderPipeline::Pass2D>;
    RenderPipeline m_pipeline{ m_shapesEnabled ? PassList{ m_shapes } : PassList{},
                               m_cursorEnabled ? PassList{ m_cursor } : PassList{} };
    RenderPipeline::Pass3D m_setLights = [this](Renderer3D& draw)
    {
        draw.lighting = m_lighting;
        draw.lighting.sunIntensity = m_controls[0];
        if (!m_controls[1])
        {
            draw.lighting.count = 0;
        }
    };

    static FlintStd::filesystem::path Library()
    {
        const auto _root = IO::ExecutableDirectory();
        return _root.Native() / "Scenes";
    }

    Impl(HWND window, const Runtime::SceneObjects& source, bool embedded, const Simulation* simulation,
         Runtime::SceneProgram program)
        : m_handle(window)
        , m_embedded(embedded)
        , m_program(FlintStd::move(program))
        , m_project{ source }
        , m_context(window)
        , m_world(simulation ? *simulation : m_local)
    {
        m_project.Sync(m_program);
        m_controls[0] = 1;
        m_controls[3] = static_cast<sf4>(ShadingModel::Lit);
        m_controls[5] = m_program.Value("Toon");
        m_controls[7] = m_program.Value("Roughness", 0.35f);
        m_controls[15] = 1;
        if (const auto _point = m_program.BindContext("PointLight"))
        {
            m_lighting.count = m_program.Count("LightCount", 0, Lighting::maxPoints);
            for (ui4 i = 0; i < m_lighting.count; ++i)
            {
                sf4 _v[8]{};
                _point(static_cast<sf4>(i), { {}, _v });
                m_lighting.points[i] = { { _v[0], _v[1], _v[2] }, _v[3], { _v[4], _v[5], _v[6] }, _v[7] };
            }
            if (!m_lighting.IsValid())
            {
                throw FlintStd::runtime_error("Invalid point light");
            }
        }
        if (m_shapesEnabled)
        {
            const auto _colors = m_program.Count("PaletteSize", 3, 256);
            for (ui4 i = 1; i <= _colors; ++i)
            {
                const auto _slot = static_cast<sf4>(i);
                m_palette.emplace_back(m_program.Value("ColorRed", 1, _slot), m_program.Value("ColorGreen", 1, _slot),
                                       m_program.Value("ColorBlue", 1, _slot), m_program.Value("ColorAlpha", 1, _slot));
            }
        }
        if ((m_tracing || m_surfaces) &&
            (int(m_tracing) + int(m_surfaces) + int(m_meshEnabled) + int(m_instances) + int(m_stream) > 1))
        {
            throw FlintStd::runtime_error("Trace and surface passes require exclusive ownership of the opaque pass");
        }
        if (m_tracing)
        {
            m_trace.Load(Library() / FlintStd::NativeString(m_program.Name() + ".spv"));
            if (const auto _init = m_program.BindContext("TraceInit"))
            {
                _init(0, { {}, FlintStd::span(m_controls).subspan<16>() });
            }
        }
        m_camera.view.verticalFov = m_program.Value("Fov", m_camera.view.verticalFov);
        ApplyCamera();
        m_start = m_camera;
        if (m_surfaces)
        {
            m_surface =
                FlintStd::make_unique<SurfacePass>(m_context, m_camera.view, m_setLights, m_project, m_program, m_pipeline);
        }
        if (m_stream)
        {
            m_terrain = FlintStd::make_unique<TerrainPass>(m_context, m_program);
        }
        if (m_meshEnabled || m_instances)
        {
            m_meshes.emplace(m_context, m_program);
        }
        if (m_instances || m_meshEnabled || m_stream)
        {
            m_pipeline.SetOpaquePass(
                [this](Renderer3D& draw)
                {
                    m_setLights(draw);
                    if (m_meshEnabled)
                    {
                        m_meshes->Preview(draw, m_camera.view, m_project);
                    }
                    if (m_instances)
                    {
                        m_meshes->Grid(draw, m_camera.view, m_project);
                    }
                    if (m_stream)
                    {
                        m_terrain->Draw(draw, m_camera.view, m_camera.manual, float(m_world.distance), m_project);
                    }
                });
        }
    }

    void ApplyCamera()
    {
        auto& _camera = m_camera;
        bool _cameraFound = false;
        for (size i = 0; i < m_project.Objects().size(); ++i)
        {
            const auto& _object = m_project.Objects()[i];
            if (!_object.Has("Camera") && !_object.Has("Trace Object"))
            {
                continue;
            }
            const auto _t = m_project.Pose(i);
            if (!_cameraFound && _object.Has("Camera"))
            {
                _cameraFound = true;
                const FlintEngine::Array _pose{ _t.position.X, _t.position.Y, _t.position.Z, _t.rotation.X, _t.rotation.Y };
                if (m_cameraPose == _pose)
                {
                    continue;
                }
                m_cameraPose = _pose;
                constexpr float _rad = FlintStd::numbers::pi_v<float> / 180;
                _camera.view = { _t.position.X,        _t.position.Y,        _t.position.Z,
                                 _t.rotation.Y * _rad, _t.rotation.X * _rad, _camera.view.verticalFov };
                // Allow rounding of the camera pose stored in degrees in the project.
                constexpr sf4 _epsilon = 0.001f;
                const auto& _view = _camera.view;
                _camera.manual = m_stream && (FlintStd::abs(_view.x - m_program.Value("CameraX")) > _epsilon ||
                                              FlintStd::abs(_view.y - m_program.Value("CameraY")) > _epsilon ||
                                              FlintStd::abs(_view.z - m_program.Value("CameraZ")) > _epsilon ||
                                              FlintStd::abs(_view.pitch - m_program.Value("CameraPitch")) > _epsilon ||
                                              FlintStd::abs(_view.yaw) > _epsilon);
            }
            else if (_object.Has("Trace Object"))
            {
                m_target = { _t.position.X, _t.position.Y, _t.position.Z, _t.scale.X, _t.scale.Y, _t.scale.Z };
            }
        }
        if (m_tracing)
        {
            ConfigureTrace(m_controls);
        }
    }

    void ConfigureTrace(const FlintEngine::Array<sf4, 23>& controls)
    {
        if (!m_parameters)
        {
            return;
        }
        FlintEngine::Array<sf4, 13> _inputs{};
        FlintStd::copy_n(controls.begin() + 16, 7, _inputs.begin());
        FlintStd::copy(m_target.begin(), m_target.end(), _inputs.begin() + 7);
        FlintEngine::Array<sf4, 14> _words{};
        const auto _limit = m_parameters(0, { _inputs, _words });
        if (_limit < 1 || _limit > 65536 || _limit != FlintStd::floor(_limit))
        {
            throw FlintStd::runtime_error("Invalid trace parameters");
        }
        m_trace.sampleLimit = static_cast<ui4>(_limit);
        m_trace.parameters = _words;
    }

    bool Key(ui4 key)
    {
        if (!m_key)
        {
            return false;
        }
        auto _next = m_controls;
        m_key(static_cast<sf4>(key), { m_controls, _next });
        if (_next == m_controls)
        {
            return false;
        }
        const auto _index = [&](size slot, ui4 limit)
        {
            const auto _value = _next[slot];
            if (_value < 0 || _value > static_cast<sf4>(limit) || _value != FlintStd::floor(_value))
            {
                throw FlintStd::runtime_error("Invalid scene control index");
            }
            return static_cast<ui4>(_value);
        };
        if (_next[0] < 0 || _next[6] < 0 || _next[6] > 1 || _next[7] < 0 || _next[7] > 1)
        {
            throw FlintStd::runtime_error("Invalid lighting or material");
        }
        if (m_tracing)
        {
            ConfigureTrace(_next);
        }
        if (m_surface)
        {
            _index(9, 3);
            m_surface->Configure(FlintStd::span(_next).subspan<5, 11>());
        }
        if (m_meshes)
        {
            m_meshes->Configure(_next[2] != 0, _index(3, 3), _index(4, 2));
        }
        m_controls = _next;
        return true;
    }

    bool Message(const MSG& message)
    {
        if (message.message == WM_RBUTTONUP && GetCapture() == m_handle)
        {
            ReleaseCapture();
        }

        if (m_spatial)
        {
            auto& _camera = m_camera;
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
                _view.pitch = FlintStd::clamp(_view.pitch + (_mouse.y - m_lastMouse.y) * 0.004f, -1.55f, 1.55f);
                m_lastMouse = _mouse;
            }
            else if (message.message == WM_MOUSEWHEEL)
            {
                _view.verticalFov = FlintStd::clamp(
                    _view.verticalFov - GET_WHEEL_DELTA_WPARAM(message.wParam) * (0.08f / WHEEL_DELTA), 0.35f, 2.1f);
            }
            else if (message.message == WM_KEYDOWN && message.wParam == 'R')
            {
                _camera = m_start;
            }
        }

#ifdef _DEBUG
        if (message.message == WM_KEYDOWN && message.wParam == VK_F11 && !(message.lParam & (1 << 30)))
        {
            const auto _display = m_context.GetDisplayInfo();
            const auto _settings = m_context.GetSettings();
            const auto _report = _settings.debugView == DebugView::Shaded
                                     ? m_pipeline.Graph().Describe(_settings.path == RenderingPath::Deferred,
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
        else if (message.message == WM_KEYDOWN && !(message.lParam & (1 << 30)) && Key(ui4(message.wParam)))
        {
#ifdef _DEBUG
            m_updateTitle = true;
#endif
            return true;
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
        const bool _tracing = m_tracing;
        const bool _instanced = m_instances;
        const bool _streaming = m_stream;
        if (!m_embedded)
        {
            m_local.aligned = m_aligned;
            m_local.elapsed += _seconds;
            if (_streaming && !m_camera.manual && !m_aligned && !IsIconic(m_handle))
            {
                m_local.distance += _seconds;
            }
        }
        if (interactive && m_spatial && GetFocus() == m_handle && !IsIconic(m_handle))
        {
            m_camera.Update(_seconds * m_moveScale);
        }

#ifdef _DEBUG
        const auto _graphics = m_context.GetSettings();
        const bool _diagnostics = _graphics.gpuTiming || (m_spatial && _graphics.debugView != DebugView::Shaded);
        if (!_tracing && !_diagnostics && !_streaming && !_instanced && m_lastTitle)
        {
            m_lastTitle = 0;
            m_updateTitle = true;
        }

        const auto _before = m_context.GetDisplayInfo();
#endif
        if (m_update)
        {
            FlintEngine::Array<ui1, 256> _keys{};
            if (interactive && GetFocus() == m_handle && GetKeyboardState(_keys.data()))
            {
                for (auto& _key : _keys)
                {
                    _key >>= 7;
                }
            }
            m_project.Animate(m_update, m_world.aligned ? 0.f : static_cast<sf4>(m_world.elapsed), seconds, _keys);
            ApplyCamera();
            if (m_scene2D)
            {
                m_scene2D->Sync(m_project.Objects(), m_project.transforms);
            }
        }
        FlintStd::optional<TraceScene> _dispatch;
        if (_tracing)
        {
            m_trace.camera = m_camera.view;
            _dispatch = m_trace.Dispatch();
        }
        const bool _rendered = m_pipeline.Render(m_context, { 0.06f, 0.08f, m_blue(float(m_world.elapsed)), 1 },
                                                 m_effect, _tracing ? &*_dispatch : nullptr);

#ifdef _DEBUG
        if (_rendered && !m_embedded)
        {
            const auto _after = m_context.GetDisplayInfo();
            if (_tracing)
            {
                if (m_updateTitle || _now - m_lastTitle >= 200)
                {
                    ShowTrace(m_handle, m_trace, _after, _graphics.exposureEV);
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
                FlintStd::snprintf(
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
                const auto _stats = m_terrain->scene.GetStats();
                const auto _budget = m_context.GetSettings().streaming.residentBytes;
                char _title[320];
                FlintStd::snprintf(_title, sizeof(_title),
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

SceneViewport::SceneViewport(HWND window, const Runtime::SceneObjects& source, bool embedded,
                             const Simulation* simulation)
    : m_impl(FlintStd::make_unique<Impl>(window, source, embedded, simulation, Runtime::SceneProgram(source, Impl::Library())))
{
}

SceneViewport::SceneViewport(HWND window, const Runtime::SceneObjects& source, Runtime::SceneProgram program)
    : m_impl(FlintStd::make_unique<Impl>(window, source, false, nullptr, FlintStd::move(program)))
{
}

SceneViewport::~SceneViewport() = default;

bool SceneViewport::Message(const MSG& message)
{
    return m_impl->Message(message);
}

void SceneViewport::Navigate(float seconds)
{
    if (m_impl->m_spatial)
    {
        m_impl->m_camera.Update(seconds * m_impl->m_moveScale);
    }
}

bool SceneViewport::Frame(float seconds, bool interactive)
{
    return m_impl->Frame(seconds, interactive);
}

bool SceneViewport::Update(const Runtime::SceneObjects& source)
{
    const auto& _objects = source.Read();
    if (!m_impl->m_program.Matches(source) || &source != &m_impl->m_project.source)
    {
        return false;
    }
    m_impl->m_project.Sync(m_impl->m_program);
    if (m_impl->m_scene2D)
    {
        m_impl->m_scene2D->Sync(_objects, m_impl->m_project.transforms);
    }
    m_impl->ApplyCamera();
    return true;
}

size SceneViewport::Pick(si4 x, si4 y) const
{
    const auto& _state = *m_impl;
    const auto& _objects = _state.m_project.Objects();
    RECT _area{};
    GetClientRect(_state.m_handle, &_area);
    const float _fit = (FlintStd::min)(_area.right / 960.f, _area.bottom / 540.f);
    if (_fit <= 0)
    {
        return _objects.size();
    }
    const float _px = x - _area.right * 0.5f;
    const float _py = _area.bottom * 0.5f - y;
    const auto _hit = _state.HasShapes() ? m_impl->Shapes().Pick(x, y, _area.right, _area.bottom) : FlintStd::nullopt;
    if (!_state.m_spatial)
    {
        return _hit.value_or(_objects.size());
    }
    const auto& _camera = _state.m_camera.view;
    const float _focal = _area.bottom * 0.5f / FlintStd::tan(_camera.verticalFov * 0.5f);
    size _fallback = _objects.size();
    for (size i = _objects.size(); i > 0; --i)
    {
        if (_hit && *_hit == i - 1)
        {
            return *_hit;
        }
        const auto& _object = _objects[i - 1];
        if (_object.Has("Terrain") || _object.Has("Instance Grid") || _object.Has("Trace Volume"))
        {
            _fallback = i - 1;
        }
        if (_object.Has("Cube") || _object.Has("Mesh Renderer") || _object.Has("Torus") || _object.Has("Cylinder") ||
            _object.Has("Tetrahedron") || _object.Has("Trace Object") || _object.Has("Floor"))
        {
            const auto _t = _state.m_project.Pose(i - 1);
            const auto _point = _camera.View().TransformPoint(_t.position);
            if (_point.Z > 0)
            {
                const float _scale = _focal / _point.Z;
                if (FlintStd::abs(_px - _point.X * _scale) <= FlintStd::abs(_t.scale.X) * _scale * 0.5f &&
                    FlintStd::abs(_py - _point.Y * _scale) <= FlintStd::abs(_t.scale.Y) * _scale * 0.5f)
                {
                    return i - 1;
                }
            }
            continue;
        }
    }
    return _fallback;
}

bool SceneViewport::ContinuousPreview() const
{
    return m_impl->m_stream || m_impl->m_tracing;
}

namespace FlintEngine::Runtime
{
    FlintStd::unique_ptr<Viewport> CreateViewport(HWND window, const SceneObjects& source, bool embedded,
                                             const Simulation* simulation)
    {
        return FlintStd::make_unique<Presentation::SceneViewport>(window, source, embedded, simulation);
    }

    bool HandleInput(Simulation& world, const MSG& message)
    {
        const auto _key = message.wParam;
        if (message.message == WM_KILLFOCUS || _key == VK_SPACE)
        {
            world.aligned = message.message == WM_KEYDOWN;
            return true;
        }
        if (_key < 256 && _key != 'G' && (message.message == WM_KEYDOWN || message.message == WM_KEYUP))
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
