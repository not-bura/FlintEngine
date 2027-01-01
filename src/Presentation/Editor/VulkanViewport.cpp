#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Memory.h"
#include "Domain/Std/Values.h"

#include "VulkanViewport.h"
#include "ViewCanvas.h"
#include <windowsx.h>
#include <algorithm>
#include <stdexcept>

namespace FlintEngine::Editor
{
    void ScenePlayback::Command(PlaybackCommand command, const SceneSession& source)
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

    void ScenePlayback::Advance(float seconds)
    {
        if (scene.Active() && !paused)
        {
            world.Advance(seconds);
        }
    }

    VulkanViewport::VulkanViewport(HWND parent, bool isPreview, FlintStd::function<void(size)> select,
                                   FlintStd::function<void(const UTF8Text&)> error)
        : m_isPreview(isPreview)
        , m_select(FlintStd::move(select))
        , m_error(FlintStd::move(error))
    {
        WNDCLASSW _type{};
        _type.hInstance = GetModuleHandleW(nullptr);
        _type.lpfnWndProc = Procedure;
        _type.lpszClassName = L"FlintVulkanViewport";
        _type.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        if (!RegisterClassW(&_type) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
        {
            throw FlintStd::runtime_error("Cannot register Vulkan viewport");
        }
        m_window = CreateWindowW(_type.lpszClassName, isPreview ? L"Preview" : L"Scene", WS_CHILD | WS_CLIPSIBLINGS, 0, 0, 1, 1,
                                 parent, nullptr, _type.hInstance, this);
        if (!m_window)
        {
            throw FlintStd::runtime_error("Cannot create Vulkan viewport");
        }
    }

    VulkanViewport::~VulkanViewport()
    {
        if (m_window)
        {
            DestroyWindow(m_window);
        }
    }

    void VulkanViewport::Fail(const FlintStd::exception& error)
    {
        m_failed = true;
        m_canvas.reset();
        m_runtime.reset();
        KillTimer(m_window, 1);
        ShowWindow(m_window, SW_HIDE);
        m_visible = false;
        m_error(UTF8Text(error.what()));
    }

    void VulkanViewport::Draw(float seconds)
    {
        if (m_canvas && m_visible)
        {
            m_dirty = !m_canvas->Draw(m_window, m_bounds.width, m_bounds.height);
            if (!m_dirty)
            {
                ++m_frames;
            }
            else
            {
                SetTimer(m_window, 1, 16, nullptr);
            }
            return;
        }
        if (m_runtime && m_visible && !IsIconic(GetAncestor(m_window, GA_ROOT)))
        {
            m_dirty = !m_runtime->Frame(seconds, m_isPreview && m_playing && !m_paused);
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
        InflateRect(&_inner, -Docking::PREVIEW_BORDER, -Docking::PREVIEW_BORDER);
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
            catch (const FlintStd::exception& error)
            {
                Fail(error);
            }
        }
    }

    void VulkanViewport::Sync(UI::Rect bounds, const SceneSession& scene, ScenePlayback& playback,
                              FlintStd::shared_ptr<const UI::Definition> view)
    {
        const bool _newView = m_view != view;
        if (_newView)
        {
            KillTimer(m_window, 1);
            m_view = FlintStd::move(view);
            m_runtime.reset();
            m_canvas.reset();
            m_playing = false;
            m_dirty = true;
            m_failed = false;
        }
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
            if (m_view)
            {
                m_visible = true;
                if (!m_canvas)
                {
                    m_canvas = FlintStd::make_unique<ViewCanvas>(m_view);
                }
                if (_resize || m_dirty)
                {
                    Draw(0);
                }
                return;
            }
            if (_restart || (_changed && m_runtime && !m_runtime->Update(_source.Source())))
            {
                m_runtime.reset();
            }
            if (!m_runtime)
            {
                m_runtime = Runtime::CreateViewport(m_window, _source.Source(), true,
                                                    _playing ? &playback.world : nullptr);
                m_dirty = true;
            }
            const bool _step = _playing && playback.paused && m_steps != playback.steps;
            const bool _focus = m_isPreview && _playing && !playback.paused && (_restart || m_paused);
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
            if ((!m_playing && m_runtime->ContinuousPreview()) || GetCapture() == m_window || m_dirty)
            {
                SetTimer(m_window, 1, 16, nullptr);
            }
            else
            {
                KillTimer(m_window, 1);
            }
        }
        catch (const FlintStd::exception& error)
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
            _view->m_canvas.reset();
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
            if (_view->m_canvas && _view->m_visible)
            {
                const auto& _playback = *_view->m_playback;
                const bool _interactive = _playback.scene.Active() && !_playback.paused &&
                                          _playback.generation == _view->m_generation;
                if (message == WM_TIMER ||
                    (message == WM_LBUTTONUP && _interactive &&
                     _view->m_canvas->Toggle(GET_X_LPARAM(data), GET_Y_LPARAM(data))))
                {
                    KillTimer(window, 1);
                    _view->Draw(0);
                    return 0;
                }
            }
            if (message == WM_TIMER && _view->m_runtime && _view->m_visible)
            {
                const auto _now = GetTickCount64();
                const bool _navigate = !_view->m_isPreview && GetCapture() == window;
                const float _seconds = FlintStd::min(0.1f, float(_now - _view->m_last) * 0.001f);
                if (_navigate)
                {
                    _view->m_runtime->Navigate(_seconds);
                }
                if (_navigate || _view->m_dirty || (!_view->m_playing && _view->m_runtime->ContinuousPreview()))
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
            if (message == WM_KILLFOCUS && _view->m_isPreview && _view->m_playing)
            {
                Runtime::HandleInput(_view->m_playback->world, { window, message, key, data });
            }
            if (_view->m_runtime &&
                (message == WM_KEYDOWN || message == WM_KEYUP || (message >= WM_MOUSEFIRST && message <= WM_MOUSELAST)))
            {
                if (message == WM_LBUTTONDOWN && !_view->m_isPreview)
                {
                    _view->m_select(_view->m_runtime->Pick(short(LOWORD(data)), short(HIWORD(data))));
                    return 0;
                }
                if (message == WM_KEYDOWN && key == VK_ESCAPE)
                {
                    SetFocus(GetParent(window));
                    return 0;
                }
                if ((_view->m_playing && !_view->m_paused) || !_view->m_isPreview)
                {
                    if (message == WM_RBUTTONDOWN || message == WM_LBUTTONDOWN)
                    {
                        SetFocus(window);
                    }
                    if (_view->m_isPreview || message == WM_RBUTTONDOWN || message == WM_RBUTTONUP ||
                        message == WM_MOUSEMOVE || message == WM_MOUSEWHEEL)
                    {
                        if (_view->m_isPreview && (message == WM_KEYDOWN || message == WM_KEYUP))
                        {
                            if (Runtime::HandleInput(_view->m_playback->world, { window, message, key, data }))
                            {
                                return 0;
                            }
                        }
                        _view->m_runtime->Message({ window, message, key, data });
                        if (!_view->m_isPreview && message == WM_RBUTTONDOWN)
                        {
                            _view->m_last = GetTickCount64();
                            SetTimer(window, 1, 16, nullptr);
                        }
                        if (!_view->m_isPreview && (message == WM_MOUSEWHEEL || message == WM_RBUTTONUP))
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
        catch (const FlintStd::exception& error)
        {
            _view->Fail(error);
        }
        return DefWindowProcW(window, message, key, data);
    }
}
