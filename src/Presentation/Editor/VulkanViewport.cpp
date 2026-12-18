#include "VulkanViewport.h"
#include <algorithm>
#include <stdexcept>

namespace FlintEngine::Editor
{
    void GamePlayback::Command(PlaybackCommand command, const SceneSession& source)
    {
        switch (command)
        {
        case PlaybackCommand::Play:
            scene = source.ForPlayback();
            world = {};
            paused = false;
            steps = 0;
            ++generation;
            break;
        case PlaybackCommand::Stop:
            scene = SceneSession::Empty();
            world = {};
            paused = false;
            ++generation;
            break;
        case PlaybackCommand::Pause:
            paused = true;
            break;
        case PlaybackCommand::Resume:
            paused = false;
            break;
        case PlaybackCommand::Step:
            if (paused)
            {
                world.Advance(1.f / 60);
                ++steps;
            }
            break;
        }
    }

    void GamePlayback::Advance(float seconds)
    {
        if (scene.Active() && !paused)
        {
            world.Advance(seconds);
        }
    }

    VulkanViewport::VulkanViewport(HWND parent, bool game, std::function<void(size)> select,
                                   std::function<void(const UTF8Text&)> error)
        : m_game(game)
        , m_select(std::move(select))
        , m_error(std::move(error))
    {
        WNDCLASSW _type{};
        _type.hInstance = GetModuleHandleW(nullptr);
        _type.lpfnWndProc = Procedure;
        _type.lpszClassName = L"FlintVulkanViewport";
        _type.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        if (!RegisterClassW(&_type) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        {
            throw std::runtime_error("Cannot register Vulkan viewport");
        }
        m_window = CreateWindowW(_type.lpszClassName, game ? L"Game" : L"Scene", WS_CHILD | WS_CLIPSIBLINGS, 0, 0, 1, 1,
                                 parent, nullptr, _type.hInstance, this);
        if (!m_window)
        {
            throw std::runtime_error("Cannot create Vulkan viewport");
        }
    }

    VulkanViewport::~VulkanViewport()
    {
        if (m_window)
        {
            DestroyWindow(m_window);
        }
    }

    void VulkanViewport::Fail(const std::exception& error)
    {
        m_failed = true;
        m_runtime.reset();
        KillTimer(m_window, 1);
        ShowWindow(m_window, SW_HIDE);
        m_visible = false;
        m_error(UTF8Text(error.what()));
    }

    void VulkanViewport::Draw(float seconds)
    {
        if (m_runtime && m_visible && !IsIconic(GetAncestor(m_window, GA_ROOT)))
        {
            m_dirty = !m_runtime->Frame(seconds, m_game && m_playing && !m_paused);
            if (!m_dirty)
            {
                ++m_frames;
            }
        }
    }

    void VulkanViewport::RevealDropOutline(UI::Rect preview)
    {
        // NOTE: The parent draws the outline behind the child swapchain. Expose only those pixels.
        const RECT _outer{ preview.x - m_bounds.x, preview.y - m_bounds.y,
                           preview.x + preview.width - m_bounds.x, preview.y + preview.height - m_bounds.y };
        const RECT _client{ 0, 0, m_bounds.width, m_bounds.height };
        RECT _intersection{};
        if (!m_visible || !IntersectRect(&_intersection, &_client, &_outer))
        {
            if (!IsRectEmpty(&m_outline))
            {
                SetWindowRgn(m_window, nullptr, TRUE);
                m_outline = {};
            }
            return;
        }
        if (EqualRect(&m_outline, &_outer))
        {
            return;
        }
        const auto _region = CreateRectRgnIndirect(&_client);
        const auto _border = CreateRectRgnIndirect(&_outer);
        auto _inner = _outer;
        InflateRect(&_inner, -Docking::PreviewBorder, -Docking::PreviewBorder);
        if (!IsRectEmpty(&_inner))
        {
            const auto _hole = CreateRectRgnIndirect(&_inner);
            CombineRgn(_border, _border, _hole, RGN_DIFF);
            DeleteObject(_hole);
        }
        CombineRgn(_region, _region, _border, RGN_DIFF);
        DeleteObject(_border);
        if (SetWindowRgn(m_window, _region, TRUE))
        {
            m_outline = _outer;
        }
        else
        {
            DeleteObject(_region);
        }
    }

    void VulkanViewport::Tick(float seconds)
    {
        if (m_playing && m_playback->generation == m_generation && !m_playback->paused)
        {
            try
            {
                Draw(seconds);
            }
            catch (const std::exception& error)
            {
                Fail(error);
            }
        }
    }

    void VulkanViewport::Sync(UI::Rect bounds, const SceneSession& scene, GamePlayback& playback)
    {
        m_playback = &playback;
        const bool _playing = playback.scene.Active();
        const auto& _source = _playing ? playback.scene : scene;
        const bool _visible = _source.Active() && bounds.width > 0 && bounds.height > 0;
        if (!_visible)
        {
            if (m_visible)
            {
                ShowWindow(m_window, SW_HIDE);
                KillTimer(m_window, 1);
                m_visible = false;
            }
            if (!_source.Active() || m_generation != playback.generation)
            {
                m_runtime.reset();
            }
            return;
        }
        const auto& _snapshot = _source.CachedSnapshot();
        const bool _restart = m_generation != playback.generation;
        const bool _changed = _restart || m_snapshot != _snapshot;
        if (m_failed && !_changed)
        {
            return;
        }
        try
        {
            m_failed = false;
            m_generation = playback.generation;
            if (_changed)
            {
                m_snapshot = _snapshot;
            }
            const bool _resize = !m_visible || bounds.width != m_bounds.width || bounds.height != m_bounds.height;
            if (_resize || bounds.x != m_bounds.x || bounds.y != m_bounds.y)
            {
                RevealDropOutline({});
                m_bounds = bounds;
                SetWindowPos(m_window, HWND_TOP, bounds.x, bounds.y, bounds.width, bounds.height,
                             SWP_NOACTIVATE | SWP_SHOWWINDOW);
            }
            if (_restart || (_changed && m_runtime && !m_runtime->Update(_source)))
            {
                m_runtime.reset();
            }
            if (!m_runtime)
            {
                m_mode = SampleMode(_source);
                m_runtime = std::make_unique<Samples::SampleRuntime>(m_window, _source, true,
                                                                     _playing ? &playback.world : nullptr);
                m_dirty = true;
            }
            const bool _step = _playing && playback.paused && m_steps != playback.steps;
            const bool _focus = m_game && _playing && !playback.paused && (_restart || m_paused);
            if (!m_visible || _restart || m_paused != playback.paused)
            {
                m_last = GetTickCount64();
            }
            m_visible = true;
            m_playing = _playing;
            m_paused = _playing && playback.paused;
            m_steps = playback.steps;
            if (_focus)
            {
                SetFocus(m_window);
            }
            if (_resize || _changed || m_dirty || _step)
            {
                Draw(_step ? 1.f / 60 : 0.f);
            }
            if ((!m_playing && (m_mode == 5 || m_mode == 7)) || GetCapture() == m_window || m_dirty)
            {
                SetTimer(m_window, 1, 16, nullptr);
            }
            else
            {
                KillTimer(m_window, 1);
            }
        }
        catch (const std::exception& error)
        {
            Fail(error);
        }
    }

    LRESULT CALLBACK VulkanViewport::Procedure(HWND window, UINT message, WPARAM key, LPARAM data)
    {
        if (message == WM_NCCREATE)
        {
            SetWindowLongPtrW(window, GWLP_USERDATA,
                              reinterpret_cast<LONG_PTR>(reinterpret_cast<CREATESTRUCTW*>(data)->lpCreateParams));
        }
        auto* _view = reinterpret_cast<VulkanViewport*>(GetWindowLongPtrW(window, GWLP_USERDATA));
        if (!_view)
        {
            return DefWindowProcW(window, message, key, data);
        }
        if (message == WM_DESTROY)
        {
            _view->m_runtime.reset();
            _view->m_window = nullptr;
        }
        if (message == WM_ERASEBKGND)
        {
            return 1;
        }
        if (message == WM_PAINT)
        {
            PAINTSTRUCT _paint{};
            BeginPaint(window, &_paint);
            EndPaint(window, &_paint);
            return 0;
        }
        try
        {
            if (message == WM_TIMER && _view->m_runtime && _view->m_visible)
            {
                const auto _now = GetTickCount64();
                const bool _navigate = !_view->m_game && GetCapture() == window;
                const float _seconds = std::min(0.1f, float(_now - _view->m_last) * 0.001f);
                if (_navigate)
                {
                    _view->m_runtime->Navigate(_seconds);
                }
                if (_navigate || _view->m_dirty || (!_view->m_playing && (_view->m_mode == 5 || _view->m_mode == 7)))
                {
                    _view->Draw(0);
                }
                else
                {
                    KillTimer(window, 1);
                }
                _view->m_last = _now;
                return 0;
            }
            if (message == WM_KILLFOCUS && _view->m_game && _view->m_playing)
            {
                _view->m_playback->world.aligned = false;
            }
            if (_view->m_runtime &&
                (message == WM_KEYDOWN || message == WM_KEYUP || (message >= WM_MOUSEFIRST && message <= WM_MOUSELAST)))
            {
                if (message == WM_LBUTTONDOWN && !_view->m_game)
                {
                    _view->m_select(_view->m_runtime->Pick(short(LOWORD(data)), short(HIWORD(data))));
                    return 0;
                }
                if (message == WM_KEYDOWN && key == VK_ESCAPE)
                {
                    SetFocus(GetParent(window));
                    return 0;
                }
                if ((_view->m_playing && !_view->m_paused) || !_view->m_game)
                {
                    if (message == WM_RBUTTONDOWN || message == WM_LBUTTONDOWN)
                    {
                        SetFocus(window);
                    }
                    if (_view->m_game || message == WM_RBUTTONDOWN || message == WM_RBUTTONUP ||
                        message == WM_MOUSEMOVE || message == WM_MOUSEWHEEL)
                    {
                        if (_view->m_game && (message == WM_KEYDOWN || message == WM_KEYUP))
                        {
                            auto& _world = _view->m_playback->world;
                            if (key == VK_SPACE)
                            {
                                _world.aligned = message == WM_KEYDOWN;
                                return 0;
                            }
                            if ((key >= '0' && key <= '9') || key == VK_OEM_PERIOD ||
                                (key < 128 &&
                                 std::string_view("MUIOFXZYKJLT").find(char(key)) != std::string_view::npos))
                            {
                                if (message == WM_KEYDOWN && !(data & (1LL << 30)))
                                {
                                    _world.commands.push_back(static_cast<ui4>(key));
                                }
                                return 0;
                            }
                        }
                        _view->m_runtime->Message({ window, message, key, data });
                        if (!_view->m_game && message == WM_RBUTTONDOWN)
                        {
                            _view->m_last = GetTickCount64();
                            SetTimer(window, 1, 16, nullptr);
                        }
                        if (!_view->m_game && (message == WM_MOUSEWHEEL || message == WM_RBUTTONUP))
                        {
                            _view->Draw(0);
                        }
                        return 0;
                    }
                }
                if (message == WM_KEYDOWN || message == WM_KEYUP)
                {
                    if (GetCapture() == window)
                    {
                        return 0;
                    }
                    return SendMessageW(GetParent(window), message, key, data);
                }
            }
        }
        catch (const std::exception& error)
        {
            _view->Fail(error);
        }
        return DefWindowProcW(window, message, key, data);
    }
}
