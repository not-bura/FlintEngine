#include <windows.h>
#include <optional>
#include <cmath>
#include <algorithm>
#include <cstdio>
#include <vector>
#include "GUI.h"
#include "Infrastructure/GL/Camera3D.h"
#include "TerrainDemo.h"
#include "Infrastructure/GL/RenderPipeline.h"
#include "Domain/Math/Point2DConversions.h"
#include "Domain/UTF8/UTF8.h"

using namespace FlintEngine;

using namespace std;

Window::Window(const HWND handle, const UTF8String taskName, const UTF8String windowName, const UTF8String menuName)
    : m_handle(handle)
    , m_taskName(taskName)
    , m_windowName(windowName)
    , m_menuName(menuName)
    , m_style(0)
    , m_icon(0)
    , m_smallIcon(0)
    , m_cursor(0)
    , m_position(Vector2Int{})
    , m_size(Vector2Int{})
{
}

static TextureHandle CreateChecker(RenderContext& context)
{
    constexpr ui4 _side = 8;
    std::vector<Color32> _pixels;
    _pixels.reserve(_side * _side);

    for (ui4 y = 0; y < _side; ++y)
    {
        for (ui4 x = 0; x < _side; ++x)
        {
            const ui1 _value = (x + y) % 2 == 0 ? 255 : 64;
            _pixels.emplace_back(_value, _value, _value, 255);
        }
    }

    return context.CreateTexture(_side, _side, _pixels);
}

static MeshHandle CreateCube(RenderContext& context)
{
    constexpr Color01 _front{ 1, 0.35f, 0.12f, 1 };
    constexpr Color01 _back{ 0.18f, 0.38f, 1, 1 };
    constexpr Color01 _side{ 0.1f, 0.82f, 0.7f, 1 };
    constexpr Color01 _top{ 1, 0.8f, 0.32f, 1 };
    const Vertex3D _vertices[] = {
        { { -1, -1, -1 }, _front, 0, 1 }, { { 1, -1, -1 }, _front, 1, 1 }, { { 1, 1, -1 }, _front, 1, 0 },
        { { -1, 1, -1 }, _front, 0, 0 },  { { -1, -1, 1 }, _back, 0, 1 },  { { 1, -1, 1 }, _back, 1, 1 },
        { { 1, 1, 1 }, _back, 1, 0 },     { { -1, 1, 1 }, _back, 0, 0 },   { { -1, -1, -1 }, _side, 0, 1 },
        { { -1, 1, -1 }, _side, 1, 1 },   { { -1, 1, 1 }, _side, 1, 0 },   { { -1, -1, 1 }, _side, 0, 0 },
        { { 1, -1, -1 }, _side, 0, 1 },   { { 1, 1, -1 }, _side, 1, 1 },   { { 1, 1, 1 }, _side, 1, 0 },
        { { 1, -1, 1 }, _side, 0, 0 },    { { -1, 1, -1 }, _top, 0, 1 },   { { 1, 1, -1 }, _top, 1, 1 },
        { { 1, 1, 1 }, _top, 1, 0 },      { { -1, 1, 1 }, _top, 0, 0 },    { { -1, -1, -1 }, _top, 0, 1 },
        { { 1, -1, -1 }, _top, 1, 1 },    { { 1, -1, 1 }, _top, 1, 0 },    { { -1, -1, 1 }, _top, 0, 0 }
    };

    // NOTE: Submit the far face after the near face to exercise depth testing at zero rotation.
    static constexpr ui4 _indices[] = { 0,  1,  2,  0,  2,  3,  4,  5,  6,  4,  6,  7,  8,  9,  10, 8,  10, 11,
                                        12, 13, 14, 12, 14, 15, 16, 17, 18, 16, 18, 19, 20, 21, 22, 20, 22, 23 };

    return context.CreateMesh(_vertices, _indices);
}

static InstanceHandle CreateCity(RenderContext& context)
{
    // NOTE: An odd grid also exercises partial compute workgroups.
    std::vector<ModelView> _models;
    _models.reserve(129 * 129);
    for (int z = -64; z <= 64; ++z)
    {
        for (int x = -64; x <= 64; ++x)
        {
            const float _height = 0.35f + float((x * x + 3 * z * z + x * z) % 17) * 0.08f;
            auto& _m = _models.emplace_back().m_values;
            _m[0] = _m[10] = 0.62f;
            _m[5] = _height;
            _m[12] = 2.f * x;
            _m[13] = _height - 1.8f;
            _m[14] = 2.f * z;
        }
    }
    return context.CreateInstances(_models);
}

struct FlyCamera
{
    Camera3D m_view;
    bool m_manual = false;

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
            m_manual = true;
            m_view.m_yaw += _turn * seconds * 1.6f;
            m_view.m_pitch = std::clamp(m_view.m_pitch + _tilt * seconds * 1.6f, -1.55f, 1.55f);
        }
        if (_length > 0)
        {
            const float _step = seconds * (_held(VK_SHIFT) ? 12.f : 3.f) / _length;
            m_view.Move(_right * _step, _up * _step, _forward * _step);
        }
    }
};

static void DrawCube(Renderer3D& draw, const Camera3D& camera, MeshHandle mesh, float angle, const Material& material)
{
    const float _c = std::cos(angle);
    const float _s = std::sin(angle);
    const float _tilt = 0.4f * std::sin(angle * 0.5f);
    const float _u = std::cos(_tilt);
    const float _v = std::sin(_tilt);
    const ModelView _transform{ { _c, _s * _v, -_s * _u, 0, 0, _u, _v, 0, _s, -_c * _v, _c * _u, 0, 0, 0, 5, 1 } };
    draw.m_camera.m_verticalFov = camera.m_verticalFov;
    draw.Mesh(mesh, camera.Apply(_transform), material);
}

static void DrawScene(Renderer2D& draw)
{
    draw.Rect({ 160, 155 }, 220, 220, { 0.23f, 0.45f, 1, 1 });
    draw.Triangle({ 480, 90 }, { 335, 375 }, { 625, 375 }, { 1, 0.45f, 0.25f, 1 });
    draw.Circle({ 640, 265 }, 115, { 0.16f, 0.9f, 0.72f, 0.8f });
}

void Window::DrawCursor(Renderer2D& draw)
{
    POINT _cursor{};
    GetCursorPos(&_cursor);
    ScreenToClient(m_handle, &_cursor);
    auto _mouse = XYCast<Point2D>(Vector2{ float(_cursor.x), float(_cursor.y) });

    draw.Line({ 480, 270 }, _mouse, 3, { 1, 1, 1, 0.6f });
    draw.Circle(_mouse, 10, { 1, 1, 1, 1 });
}

static LRESULT CALLBACK WindowProcedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
{
    if (message == WM_DESTROY)
    {
        PostQuitMessage(0);
        return 0;
    }
    if (message == WM_KEYDOWN && wParam == VK_ESCAPE)
    {
        DestroyWindow(window);
        return 0;
    }
    return DefWindowProc(window, message, wParam, lParam);
}
Window::Window(Window&& other) noexcept
    : m_handle(other.m_handle)
    , m_taskName(other.m_taskName)
    , m_windowName(other.m_windowName)
    , m_menuName(other.m_menuName)
    , m_style(other.m_style)
    , m_icon(other.m_icon)
    , m_smallIcon(other.m_smallIcon)
    , m_cursor(other.m_cursor)
    , m_position(other.m_position)
    , m_size(other.m_size)
{
    other.m_handle = nullptr;
}

Window::~Window()
{
    if (m_handle != nullptr)
    {
    }
}

optional<Window> Window::TryCreate(const HINSTANCE instance, const LPRECT rect, const int showCommand)
{
    // NOTE: Registerした名前とCreateWindowする名前は一致させる必要がある
    const auto _className = UTF8String{ "FlintEngine Class" };
    const auto _windowName = UTF8String{ "FlintEngine Window" };
    const auto _menuName = UTF8String{ "FlintEngine Menu" };
    const auto _icon = LoadIcon(nullptr, IDI_APPLICATION);

    WNDCLASSEX _wcex;
    _wcex.cbSize = sizeof(WNDCLASSEX);

    // NOTE: 実質標準のWin3.0からのフィールド
    _wcex.style = (CS_HREDRAW | CS_VREDRAW);

    _wcex.lpfnWndProc = (WNDPROC)WindowProcedure;

    _wcex.cbClsExtra = 0;
    _wcex.cbWndExtra = 0;

    _wcex.hInstance = instance;

    _wcex.hIcon = _icon;
    _wcex.hCursor = LoadCursor(nullptr, IDC_ARROW);

    _wcex.hbrBackground = nullptr;

    _wcex.lpszMenuName = nullptr;
    _wcex.lpszClassName = _className;

    // NOTE: 実質標準のWin4.0からのフィールド
    _wcex.hIconSm = _icon;

    if (false == RegisterClassEx(&_wcex))
    {
        MessageBox(nullptr, "Failed Subscribe Window", nullptr, MB_OK);
        return nullopt;
    }

    DWORD _style = WS_OVERLAPPEDWINDOW;

    AdjustWindowRectEx(rect, _style, false, WS_EX_APPWINDOW);
    const HWND _handle =
        CreateWindowEx(WS_EX_APPWINDOW, _className, _windowName, _style, rect->left, rect->top,
                       rect->right - rect->left, rect->bottom - rect->top, nullptr, nullptr, instance, nullptr);

    if (nullptr == _handle)
    {
        MessageBox(nullptr, "Failed Create Window", nullptr, MB_OK);
        return nullopt;
    }

    ShowWindow(_handle, showCommand);
    UpdateWindow(_handle);

    return Window{ _handle, _className, _windowName, _menuName };
}

static void ChangeGraphicsSettings(RenderContext& context, WPARAM key)
{
    auto _settings = context.GetSettings();
    switch (key)
    {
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

static void ShowGraphicsSettings(HWND window, const RenderContext& context)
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
                  "Brightness %.0f%%",
                  _settings.m_path == RenderingPath::Forward ? "Forward" : "Deferred", _tone, _settings.m_exposureEV,
                  _settings.m_bloomStrength, _settings.m_shadowResolution, _display.m_pipelineCount,
                  _display.m_cacheBytes, _display.m_sceneWidth, _display.m_sceneHeight, _display.m_outputWidth,
                  _display.m_outputHeight, _display.m_samples, _sampleFallback, _filter, _mode, _fallback,
                  _settings.m_brightness * 100.f);
    SetWindowTextA(window, _title);
}

int Window::Run()
{
    try
    {
        RenderContext _context(m_handle);
        RenderPipeline _pipeline({ DrawScene }, { [this](Renderer2D& draw) { DrawCursor(draw); } });

        RenderPipeline _preview({}, { [this](Renderer2D& draw) { DrawCursor(draw); } });
        RenderPipeline _mixed({ DrawScene }, { [this](Renderer2D& draw) { DrawCursor(draw); } });
        bool _aligned = false;
        auto* _active = &_pipeline;
        const auto _start = GetTickCount64();
        auto _cube = MeshHandle::Invalid;
        auto _checker = TextureHandle::None;
        Material _material;
        bool _points = false;
        bool _boost = false;
        const auto _setLights = [&_points, &_boost](Renderer3D& draw)
        {
            auto& _lights = draw.m_lighting;
            _lights.m_sunIntensity = _boost ? 8.f : 1.f;
            _lights.m_count = _points ? 2u : 0u;
            _lights.m_points[0] = { { -2, 1, 3 }, 5, { 1, 0.15f, 0.05f }, 1.5f };
            _lights.m_points[1] = { { 2, 0, 3 }, 5, { 0.1f, 0.4f, 1 }, 2.f };
        };

        FlyCamera _cubeCamera;
        FlyCamera _terrainCamera;
        POINT _lastMouse{};
        const auto _drawCube =
            [&_setLights, &_cubeCamera, &_aligned, _start, &_cube, &_context, &_material](Renderer3D& draw)
        {
            if (_cube == MeshHandle::Invalid)
            {
                _cube = CreateCube(_context);
            }

            const float _angle = _aligned ? 0.f : float((GetTickCount64() - _start) * 0.001);
            _setLights(draw);
            DrawCube(draw, _cubeCamera.m_view, _cube, _angle, _material);

            constexpr Color01 _gray{ 0.55f, 0.55f, 0.55f, 1.f };
            static const Vertex3D _floor[]{ { { -5, -1.8f, 2 }, _gray },
                                            { { 5, -1.8f, 2 }, _gray },
                                            { { 5, -1.8f, 12 }, _gray },
                                            { { -5, -1.8f, 12 }, _gray } };
            static constexpr ui4 _indices[]{ 0, 1, 2, 0, 2, 3 };
            draw.Mesh(_floor, _indices, _cubeCamera.m_view.View());
        };
        _preview.SetOpaquePass(_drawCube);
        _mixed.SetOpaquePass(_drawCube);

        RenderPipeline _cityPass{};
        auto _city = InstanceHandle::Invalid;
        const FlyCamera _cityStart{ { 0, 6, -12, 0, 0.35f } };
        auto _cityCamera = _cityStart;
        _cityPass.SetOpaquePass(
            [&](Renderer3D& draw)
            {
                if (_cube == MeshHandle::Invalid)
                {
                    _cube = CreateCube(_context);
                }
                if (_city == InstanceHandle::Invalid)
                {
                    _city = CreateCity(_context);
                }

                _setLights(draw);
                draw.m_camera.m_far = 90.f;
                draw.m_camera.m_verticalFov = _cityCamera.m_view.m_verticalFov;
                draw.Instances(_cube, _city, _cityCamera.m_view.View(), _material);
            });

        RenderPipeline _terrainPass{};
        std::unique_ptr<StreamingScene> _terrain;
        float _distance = 0.f;
        auto _lastTick = GetTickCount64();
        ui8 _lastTitle = 0;
        _terrainPass.SetOpaquePass(
            [&](Renderer3D& draw)
            {
                if (!_terrain)
                {
                    _terrain = std::make_unique<StreamingScene>(_context, CreateTerrain(_context));
                }

                draw.m_camera.m_far = 25.f;
                auto& _camera = _terrainCamera.m_view;
                if (!_terrainCamera.m_manual)
                {
                    _camera.m_x = 12.f * std::sin(0.23f * _distance);
                    _camera.m_y = 4.f;
                    _camera.m_z = 24.f * std::sin(0.13f * _distance);
                    _camera.m_pitch = 0.48f;
                }

                draw.m_camera.m_verticalFov = _camera.m_verticalFov;
                _setLights(draw);
                _terrain->Draw(draw, _camera.View(), _context.GetSettings().m_streaming);
            });

        auto _effect = CompositeEffect::Copy;
        bool _updateTitle = true;
        MSG _message{};

        while (true)
        {
            while (PeekMessage(&_message, nullptr, 0, 0, PM_REMOVE))
            {
                if (_message.message == WM_QUIT)
                {
                    return int(_message.wParam);
                }

                if (_message.message == WM_RBUTTONUP && GetCapture() == m_handle)
                {
                    ReleaseCapture();
                }
                if (_active != &_pipeline)
                {
                    auto& _camera = _active == &_cityPass      ? _cityCamera
                                    : _active == &_terrainPass ? _terrainCamera
                                                               : _cubeCamera;
                    auto& _view = _camera.m_view;
                    const POINT _mouse{ short(LOWORD(_message.lParam)), short(HIWORD(_message.lParam)) };
                    if (_message.message == WM_RBUTTONDOWN)
                    {
                        SetCapture(m_handle);
                        _lastMouse = _mouse;
                    }
                    else if (_message.message == WM_MOUSEMOVE && GetCapture() == m_handle &&
                             (_message.wParam & MK_RBUTTON))
                    {
                        _camera.m_manual = true;
                        _view.m_yaw += (_mouse.x - _lastMouse.x) * 0.004f;
                        _view.m_pitch = std::clamp(_view.m_pitch + (_mouse.y - _lastMouse.y) * 0.004f, -1.55f, 1.55f);
                        _lastMouse = _mouse;
                    }
                    else if (_message.message == WM_MOUSEWHEEL)
                    {
                        _view.m_verticalFov = std::clamp(_view.m_verticalFov - GET_WHEEL_DELTA_WPARAM(_message.wParam) *
                                                                                   (0.08f / WHEEL_DELTA),
                                                         0.35f, 2.1f);
                    }
                    else if (_message.message == WM_KEYDOWN && _message.wParam == 'R')
                    {
                        _camera = _active == &_cityPass ? _cityStart : FlyCamera{};
                    }
                }

                if (_message.message == WM_KEYDOWN &&
                    ((_message.wParam >= VK_F1 && _message.wParam <= VK_F9) || _message.wParam == 'B' ||
                     _message.wParam == 'C' || _message.wParam == 'H' || _message.wParam == VK_PRIOR ||
                     _message.wParam == VK_NEXT) &&
                    !(_message.lParam & (1 << 30)))
                {
                    ChangeGraphicsSettings(_context, _message.wParam);
                    _updateTitle = true;
                }
                else if (_message.message == WM_KEYDOWN && _message.wParam == 'J' && !(_message.lParam & (1 << 30)))
                {
                    _boost = !_boost;
                }
                else if (_message.message == WM_KEYDOWN && _message.wParam == 'L' && !(_message.lParam & (1 << 30)))
                {
                    _points = !_points;
                }
                else if (_message.message == WM_KEYDOWN && _message.wParam == 'M' && !(_message.lParam & (1 << 30)))
                {
                    switch (_material.m_shading)
                    {
                    case ShadingModel::Lit:
                        _material.m_shading = ShadingModel::Unlit;
                        break;
                    case ShadingModel::Unlit:
                        _material.m_shading = ShadingModel::PBR;
                        _material.m_metallic = 0.8f;
                        _material.m_roughness = 0.35f;
                        break;
                    case ShadingModel::PBR:
                        _material.m_shading = ShadingModel::Lit;
                        break;
                    }
                }
                else if (_message.message == WM_KEYDOWN && _message.wParam == 'T' && !(_message.lParam & (1 << 30)))
                {
                    if (_checker == TextureHandle::None)
                    {
                        _checker = CreateChecker(_context);
                    }

                    if (_material.m_texture == TextureHandle::None)
                    {
                        _material.m_texture = _checker;
                        _material.m_filter = TextureFilter::Nearest;
                    }
                    else if (_material.m_filter == TextureFilter::Nearest)
                    {
                        _material.m_filter = TextureFilter::Linear;
                    }
                    else
                    {
                        _material.m_texture = TextureHandle::None;
                    }
                }
                else if (_message.message == WM_KEYDOWN && _message.wParam == '6')
                {
                    _active = &_cityPass;
                    _updateTitle = true;
                }
                else if (_message.message == WM_KEYDOWN && _message.wParam == '5')
                {
                    _active = &_terrainPass;
                    _updateTitle = true;
                }
                else if (_message.message == WM_KEYDOWN && _message.wParam == '4')
                {
                    _active = &_mixed;
                }
                else if (_message.message == WM_KEYDOWN && _message.wParam == '3')
                {
                    _active = &_preview;
                }
                else if (_message.message == WM_KEYDOWN && _message.wParam == '2')
                {
                    _active = &_pipeline;
                }
                else if (_message.wParam == VK_SPACE &&
                         (_message.message == WM_KEYDOWN || _message.message == WM_KEYUP))
                {
                    _aligned = _message.message == WM_KEYDOWN;
                }
                else if (_message.message == WM_KEYDOWN && _message.wParam == 'G')
                {
                    _effect = CompositeEffect::Grayscale;
                }
                else if (_message.message == WM_KEYUP && _message.wParam == 'G')
                {
                    _effect = CompositeEffect::Copy;
                }

                TranslateMessage(&_message);
                DispatchMessage(&_message);
            }

            if (GetFocus() != m_handle)
            {
                _aligned = false;
                _effect = CompositeEffect::Copy;
            }

            const auto _now = GetTickCount64();
            const bool _instanced = _active == &_cityPass;
            const bool _streaming = _active == &_terrainPass;
            const float _seconds = float((std::min)(ui8(_now - _lastTick), ui8(100))) * 0.001f;
            if (_active != &_pipeline && GetFocus() == m_handle && !IsIconic(m_handle))
            {
                (_instanced ? _cityCamera : _streaming ? _terrainCamera : _cubeCamera).Update(_seconds);
            }
            if (_streaming && !_terrainCamera.m_manual && !_aligned && !IsIconic(m_handle))
            {
                _distance += _seconds;
            }
            _lastTick = _now;

            if (!_streaming && !_instanced && _lastTitle)
            {
                _lastTitle = 0;
                _updateTitle = true;
            }

            const auto _before = _context.GetDisplayInfo();
            if (_active->Render(_context, { 0.06f, 0.08f, 0.14f, 1 }, _effect))
            {
                const auto _after = _context.GetDisplayInfo();
                if (_instanced && (_updateTitle || _now - _lastTitle >= 250))
                {
                    const auto _settings = _context.GetSettings();
                    char _title[256];
                    std::snprintf(
                        _title, sizeof(_title),
                        "FlintEngine Window | %s | GPU culling %s | %llu / %llu visible | %llu shadow | %u batches",
                        _settings.m_path == RenderingPath::Forward ? "Forward" : "Deferred",
                        _settings.m_frustumCulling ? "on" : "off", _after.m_visibleInstances, _after.m_instances,
                        _after.m_shadowInstances, _after.m_instanceBatches);
                    SetWindowTextA(m_handle, _title);
                    _lastTitle = _now;
                    _updateTitle = false;
                }
                else if (_streaming && (_updateTitle || _now - _lastTitle >= 300))
                {
                    const auto _stats = _terrain->GetStats();
                    const auto _budget = _context.GetSettings().m_streaming.m_residentBytes;
                    char _title[320];
                    std::snprintf(_title, sizeof(_title),
                                  "FlintEngine Window | %s | %u tested / %u visible / %u culled | %llu tris | %u tex | "
                                  "%u proxy | "
                                  "%.1f/%llu MiB | %llu KiB | %u pending | %u evicted | %u failed",
                                  _context.GetSettings().m_path == RenderingPath::Forward ? "Forward" : "Deferred",
                                  _stats.m_tested, _stats.m_visible, _stats.m_culled, _stats.m_triangles,
                                  _stats.m_textured, _stats.m_proxies, double(_stats.m_residentBytes) / (1 << 20),
                                  _budget >> 20, _stats.m_uploadBytes >> 10, _stats.m_pending, _stats.m_evicted,
                                  _stats.m_failed);
                    SetWindowTextA(m_handle, _title);
                    _lastTitle = _now;
                    _updateTitle = false;
                }
                else if (!_streaming && !_instanced &&
                         (_updateTitle || _before.m_outputWidth != _after.m_outputWidth ||
                          _before.m_outputHeight != _after.m_outputHeight))
                {
                    ShowGraphicsSettings(m_handle, _context);
                    _updateTitle = false;
                }
            }

            if (IsIconic(m_handle))
            {
                WaitMessage();
            }
        }
    }
    catch (const std::exception& error)
    {
        MessageBoxA(nullptr, error.what(), "FlintEngine Vulkan", MB_ICONERROR);
        return 1;
    }
}
