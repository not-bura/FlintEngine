#include "WorkspaceFile.h"
#include "EditorRenderer.h"
#include <algorithm>
#include <windows.h>
#include <windowsx.h>
#include <dwmapi.h>

namespace
{
    using namespace FlintEngine::UI;
    using namespace FlintEngine::Editor;
    FlintEngine::Editor::SceneSession session;
    std::unique_ptr<FlintEngine::Editor::Workspace> workspace;

    HWND mainWindow{};
    std::shared_ptr<const Definition> definition;
    constexpr LONG captionButtonWidth = Docking::CaptionButtonWidth;
    enum class CaptionButton
    {
        None,
        Minimize,
        Maximize,
        Close
    };

    struct Caption
    {
        std::unique_ptr<EditorRenderer> m_renderer;
        DrawCommandBuffer m_commands;
        bool m_failed = false;
        CaptionButton m_hover = CaptionButton::None;
        CaptionButton m_pressed = CaptionButton::None;
    };
    Caption mainCaption;

    struct Floating
    {
        HWND m_window{};
        Workspace m_view;
        Caption m_caption;
        std::vector<Index> m_titles;

        explicit Floating(Index panel)
            : m_view(definition, session)
        {
            m_view.m_docking.Isolate(panel);
        }
    };
    std::vector<std::unique_ptr<Floating>> floating;

    void Arrange(HWND window, Workspace& view)
    {
        RECT _rect{};
        GetClientRect(window, &_rect);
        view.Arrange({ 0, 0, static_cast<si4>(_rect.right), static_cast<si4>(_rect.bottom) });
        InvalidateRect(window, nullptr, FALSE);
    }

    void UpdateViews()
    {
        if (!workspace)
        {
            return;
        }
        workspace->Refresh();
        Arrange(mainWindow, *workspace);
        for (const auto& item : floating)
        {
            item->m_view.Refresh();
            Arrange(item->m_window, item->m_view);
            auto _panels = item->m_view.m_docking.Panels();
            if (_panels != item->m_titles)
            {
                std::string _title;
                for (auto panel : _panels)
                {
                    if (!_title.empty())
                    {
                        _title += "  |  ";
                    }
                    _title += definition->Get(definition->m_elements[panel.m_value].m_text);
                }
                const auto _length = MultiByteToWideChar(CP_UTF8, 0, _title.c_str(), -1, nullptr, 0);
                std::wstring _caption(_length, L'\0');
                MultiByteToWideChar(CP_UTF8, 0, _title.c_str(), -1, _caption.data(), _length);
                SetWindowTextW(item->m_window, _caption.c_str());
                item->m_titles = std::move(_panels);
            }
        }
    }

    void CancelPreview();

    void CloseFloating(Floating& item, bool restore)
    {
        CancelPreview();
        if (restore)
        {
            for (auto panel : item.m_view.m_docking.Panels())
            {
                workspace->m_docking.Restore(panel);
            }
        }
        const auto _window = item.m_window;
        DestroyWindow(_window);
        std::erase_if(floating, [=](const auto& entry) { return entry->m_window == _window; });
        if (restore)
        {
            Arrange(mainWindow, *workspace);
        }
    }

    void CloseAll()
    {
        while (!floating.empty())
        {
            CloseFloating(*floating.back(), false);
        }
    }

    void Detach(Index panel, POINT point, Workspace& source)
    {
        auto _item = std::make_unique<Floating>(panel);
        const auto _bounds = source.m_tree.Bounds(panel);
        MONITORINFO _monitor{ sizeof(MONITORINFO) };
        GetMonitorInfoW(MonitorFromPoint(point, MONITOR_DEFAULTTONEAREST), &_monitor);
        const auto& _work = _monitor.rcWork;
        const auto _width = std::min<LONG>(std::clamp(_bounds.m_width + 16, 360, 1000), _work.right - _work.left);
        const auto _height = std::min<LONG>(std::clamp(_bounds.m_height + Docking::FloatingHeaderHeight, 320, 800),
                                            _work.bottom - _work.top);
        const auto _window =
            CreateWindowW(L"FlintEditor", L"Flint Editor", WS_OVERLAPPEDWINDOW,
                          std::clamp(point.x - 60, _work.left, _work.right - _width),
                          std::clamp(point.y - Docking::FloatingHeaderHeight / 2, _work.top, _work.bottom - _height),
                          _width, _height, mainWindow, nullptr, GetModuleHandleW(nullptr), _item.get());
        if (!_window)
        {
            return;
        }
        if (!source.m_docking.Detach(panel))
        {
            DestroyWindow(_window);
            return;
        }
        _item->m_window = _window;
        floating.push_back(std::move(_item));
        UpdateViews();
        if (IsWindowVisible(mainWindow))
        {
            ShowWindow(_window, SW_SHOW);
        }
    }

    struct Destination
    {
        HWND m_window{};
        Docking* m_dock{};
    };

    Destination preview;
    POINT dragStart{};

    void CancelPreview()
    {
        if (preview.m_dock)
        {
            preview.m_dock->End(true);
            InvalidateRect(preview.m_window, nullptr, FALSE);
            preview = {};
        }
    }

    Destination DestinationAt(POINT screen)
    {
        const auto _hit = WindowFromPoint(screen);
        const auto _visible = IsWindowVisible(mainWindow);
        for (const auto& item : floating)
        {
            RECT _frame{};
            GetWindowRect(item->m_window, &_frame);
            if (_visible ? _hit == item->m_window : PtInRect(&_frame, screen))
            {
                return { item->m_window, &item->m_view.m_docking };
            }
        }
        RECT _frame{};
        GetWindowRect(mainWindow, &_frame);
        if (_visible ? _hit == mainWindow : PtInRect(&_frame, screen))
        {
            return { mainWindow, &workspace->m_docking };
        }
        return {};
    }

    void MoveDrag(HWND window, Workspace& view, POINT point)
    {
        auto& _source = view.m_docking;
        const auto _panel = _source.Dragged();
        if (_panel == Index{} || (std::abs(point.x - dragStart.x) < 5 && std::abs(point.y - dragStart.y) < 5))
        {
            CancelPreview();
            _source.Move(point.x, point.y);
            Arrange(window, view);
            return;
        }
        auto _screen = point;
        ClientToScreen(window, &_screen);
        const auto _target = DestinationAt(_screen);
        if (_target.m_window != preview.m_window)
        {
            CancelPreview();
        }
        if (_target.m_window == window)
        {
            _source.Move(point.x, point.y);
        }
        else
        {
            _source.Move(-1, -1);
            if (_target.m_dock)
            {
                if (!preview.m_dock && _target.m_dock->BeginReturn(_panel))
                {
                    preview = _target;
                }
                if (preview.m_dock)
                {
                    ScreenToClient(preview.m_window, &_screen);
                    preview.m_dock->Move(_screen.x, _screen.y);
                    InvalidateRect(preview.m_window, nullptr, FALSE);
                }
            }
        }
        InvalidateRect(window, nullptr, FALSE);
    }

    void FinishDrag(HWND window, Workspace& view, Floating* sourceWindow, POINT point)
    {
        MoveDrag(window, view, point);
        auto& _source = view.m_docking;
        const auto _panel = _source.Dragged();
        const bool _transfer = preview.m_dock && preview.m_dock->HasDrop();
        RECT _client{};
        GetClientRect(window, &_client);
        const bool _outside = _panel != Index{} && !PtInRect(&_client, point);
        _source.End(_outside || preview.m_dock);
        if (_transfer && _source.Detach(_panel))
        {
            preview.m_dock->End(false);
            preview = {};
        }
        const bool _newWindow =
            _outside && !_transfer && !preview.m_dock && (!sourceWindow || _source.Panels().size() > 1);
        CancelPreview();
        ReleaseCapture();
        if (_newWindow)
        {
            ClientToScreen(window, &point);
            Detach(_panel, point, view);
        }
        if (sourceWindow && _source.Panels().empty())
        {
            CloseFloating(*sourceWindow, false);
        }
        UpdateViews();
    }

    bool Reload(HWND window)
    {
        try
        {
            auto _def = LoadLayout(DefaultLayout());
            auto _next = std::make_unique<Workspace>(_def, session);
            CloseAll();
            definition = _def;
            workspace = std::move(_next);
            UpdateViews();
            return true;
        }
        catch (const std::exception& error)
        {
            MessageBoxA(window, error.what(), "Workspace.ui", MB_ICONERROR);
            return false;
        }
    }

    void Dispatch(Command command)
    {
        workspace->m_menu.Close(workspace->m_tree);
        if (command.m_action == Action::Reload)
        {
            Reload(mainWindow);
        }
        else if (command.m_action == Action::Exit)
        {
            PostMessageW(mainWindow, WM_CLOSE, 0, 0);
        }
        else
        {
            if (command.m_action == Action::ResetLayout)
            {
                CloseAll();
            }
            if (command.m_action == Action::ShowPanel)
            {
                for (const auto& item : floating)
                {
                    if (item->m_view.m_docking.Select(command.m_panel))
                    {
                        Arrange(item->m_window, item->m_view);
                        ShowWindow(item->m_window, IsIconic(item->m_window) ? SW_RESTORE : SW_SHOW);
                        SetForegroundWindow(item->m_window);
                        return;
                    }
                }
            }
            workspace->Execute(command);
        }
        UpdateViews();
    }

    CaptionButton ButtonAt(HWND window, POINT point)
    {
        RECT _client{};
        GetClientRect(window, &_client);
        if (!PtInRect(&_client, point) || point.y >= Docking::FloatingHeaderHeight)
        {
            return CaptionButton::None;
        }
        const auto _slot = (_client.right - 1 - point.x) / captionButtonWidth;
        return _slot < 3 ? static_cast<CaptionButton>(3 - _slot) : CaptionButton::None;
    }

    LRESULT FrameHit(HWND window, POINT point, Workspace* view, bool floatingWindow)
    {
        ScreenToClient(window, &point);
        RECT _client{};
        GetClientRect(window, &_client);
        if (!IsZoomed(window))
        {
            constexpr LONG _edge = 5;
            const bool _left = point.x < _edge;
            const bool _right = point.x >= _client.right - _edge;
            if (point.y < _edge)
            {
                return _left ? HTTOPLEFT : _right ? HTTOPRIGHT : HTTOP;
            }
            if (point.y >= _client.bottom - _edge)
            {
                return _left ? HTBOTTOMLEFT : _right ? HTBOTTOMRIGHT : HTBOTTOM;
            }
            if (_left || _right)
            {
                return _left ? HTLEFT : HTRIGHT;
            }
        }
        if (point.y < Docking::FloatingHeaderHeight && ButtonAt(window, point) == CaptionButton::None)
        {
            if (view && (floatingWindow ? view->m_docking.TabAt(point.x, point.y) ||
                                              view->m_docking.HorizontalDivider(point.x, point.y).has_value()
                                        : view->m_menu.HeaderAt(view->m_tree, point.x, point.y)))
            {
                return HTCLIENT;
            }
            return HTCAPTION;
        }
        return HTCLIENT;
    }

    void EmitCaption(HWND window, Caption& item)
    {
        RECT _client{};
        GetClientRect(window, &_client);
        const FlintEngine::Color32 _icon{ 221, 230, 239, 255 };
        auto& _commands = item.m_commands.m_commands;
        const auto _stroke = [&](si4 x, si4 y, si4 width, si4 height)
        { _commands.emplace_back(DrawRectangle{ { x, y, width, height }, _icon }); };
        for (auto button : { CaptionButton::Minimize, CaptionButton::Maximize, CaptionButton::Close })
        {
            const auto _left = static_cast<si4>(_client.right - (4 - static_cast<LONG>(button)) * captionButtonWidth);
            if (button == item.m_hover)
            {
                const auto _bg = button == CaptionButton::Close ? FlintEngine::Color32{ 194, 48, 61, 255 }
                                                                : FlintEngine::Color32{ 61, 73, 88, 255 };
                _commands.emplace_back(
                    DrawRectangle{ { _left, 0, captionButtonWidth, Docking::FloatingHeaderHeight }, _bg });
            }
            const si4 _x = _left + captionButtonWidth / 2;
            constexpr auto _y = Docking::FloatingHeaderHeight / 2;
            if (button == CaptionButton::Minimize)
            {
                _stroke(_x - 5, _y, 11, 1);
            }
            else if (button == CaptionButton::Close)
            {
                for (si4 i = -5; i <= 5; ++i)
                {
                    _stroke(_x + i, _y + i, 1, 1);
                    _stroke(_x + i, _y - i, 1, 1);
                }
            }
            else
            {
                const auto _side = IsZoomed(window) ? 9 : 11;
                _stroke(_x - 5, _y + 6 - _side, _side, 1);
                _stroke(_x - 5, _y + 5, _side, 1);
                _stroke(_x - 5, _y + 6 - _side, 1, _side);
                _stroke(_x - 6 + _side, _y + 6 - _side, 1, _side);
                if (_side == 9)
                {
                    _stroke(_x - 3, _y - 5, 9, 1);
                    _stroke(_x + 5, _y - 5, 1, 9);
                }
            }
        }
    }

    LRESULT CALLBACK Procedure(HWND window, UINT message, WPARAM key, LPARAM data)
    {
        if (message == WM_NCCREATE)
        {
            const auto* _create = reinterpret_cast<const CREATESTRUCTW*>(data);
            SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(_create->lpCreateParams));
        }
        auto* _float = reinterpret_cast<Floating*>(GetWindowLongPtrW(window, GWLP_USERDATA));
        auto* _view = _float ? &_float->m_view : workspace.get();
        auto& _caption = _float ? _float->m_caption : mainCaption;
        const POINT _point{ GET_X_LPARAM(data), GET_Y_LPARAM(data) };
        switch (message)
        {
        case WM_CREATE:
        {
            const DWM_WINDOW_CORNER_PREFERENCE _corners = DWMWCP_ROUND;
            DwmSetWindowAttribute(window, DWMWA_WINDOW_CORNER_PREFERENCE, &_corners, sizeof(_corners));
            return 0;
        }
        case WM_NCCALCSIZE:
            if (IsZoomed(window))
            {
                auto& _rect = *reinterpret_cast<RECT*>(data);
                MONITORINFO _monitor{ sizeof(MONITORINFO) };
                if (GetMonitorInfoW(MonitorFromRect(&_rect, MONITOR_DEFAULTTONEAREST), &_monitor))
                {
                    _rect = _monitor.rcWork;
                }
            }
            return 0;
        case WM_GETMINMAXINFO:
        {
            auto& _limits = *reinterpret_cast<MINMAXINFO*>(data);
            _limits.ptMinTrackSize = _float ? POINT{ 350, 140 } : POINT{ 560, 320 };
            return 0;
        }
        case WM_NCHITTEST:
            return FrameHit(window, _point, _view, _float != nullptr);
        case WM_NCACTIVATE:
            return DefWindowProcW(window, message, key, -1);
        case WM_SIZE:
            if (_view)
            {
                Arrange(window, *_view);
            }
            return 0;
        case WM_CANCELMODE:
        case WM_KILLFOCUS:
        case WM_CAPTURECHANGED:
            if (workspace)
            {
                _caption.m_pressed = CaptionButton::None;
                CancelPreview();
                _view->m_docking.End(true);
                workspace->m_menu.Close(workspace->m_tree);
                if (GetCapture() == window)
                {
                    ReleaseCapture();
                }
                Arrange(window, *_view);
            }
            return 0;
        case WM_SETCURSOR:
            if (_view && LOWORD(data) == HTCLIENT && !workspace->m_menu.Open())
            {
                POINT _cursor{};
                GetCursorPos(&_cursor);
                ScreenToClient(window, &_cursor);
                if (const auto _axis = _view->m_docking.HorizontalDivider(_cursor.x, _cursor.y))
                {
                    SetCursor(LoadCursorW(nullptr, *_axis ? IDC_SIZEWE : IDC_SIZENS));
                    return TRUE;
                }
            }
            break;
        case WM_SYSKEYDOWN:
            if (key != VK_F10)
            {
                break;
            }
            [[fallthrough]];
        case WM_KEYDOWN:
            if (!workspace)
            {
                return 0;
            }
            if (key == VK_ESCAPE)
            {
                SendMessageW(window, WM_CANCELMODE, 0, 0);
            }
            else if (!workspace->m_docking.Busy() && !_view->m_docking.Busy())
            {
                auto& _menu = workspace->m_menu;
                if (!_float && (key == VK_F10 || (_menu.Open() && key >= VK_LEFT && key <= VK_DOWN)))
                {
                    _menu.Navigate(workspace->m_tree, (key == VK_RIGHT) - (key == VK_LEFT),
                                   (key == VK_DOWN) - (key == VK_UP));
                    InvalidateRect(window, nullptr, FALSE);
                }
                else if (_menu.Open() && key == VK_RETURN)
                {
                    Dispatch(_menu.Accept(workspace->m_tree));
                }
                else if (key == VK_F5)
                {
                    Dispatch({ Action::Reload });
                }
                else if (GetKeyState(VK_CONTROL) & 0x8000)
                {
                    if (key == 'Z')
                    {
                        Dispatch({ Action::Undo });
                    }
                    if (key == 'Y')
                    {
                        Dispatch({ Action::Redo });
                    }
                }
            }
            return 0;
        case WM_MOUSELEAVE:
            _caption.m_hover = CaptionButton::None;
            InvalidateRect(window, nullptr, FALSE);
            return 0;
        case WM_MOUSEMOVE:
            if (_view && !_view->m_docking.Busy())
            {
                const auto _hover = ButtonAt(window, _point);
                if (_hover != _caption.m_hover)
                {
                    _caption.m_hover = _hover;
                    TRACKMOUSEEVENT _track{ sizeof(TRACKMOUSEEVENT), TME_LEAVE, window, 0 };
                    TrackMouseEvent(&_track);
                    InvalidateRect(window, nullptr, FALSE);
                }
            }
            if (_view && _view->m_docking.Busy())
            {
                MoveDrag(window, *_view, _point);
            }
            else if (!_float && workspace && workspace->m_menu.Open())
            {
                workspace->m_menu.Move(workspace->m_tree, _point.x, _point.y);
                InvalidateRect(window, nullptr, FALSE);
            }
            return 0;
        case WM_LBUTTONUP:
            if (_caption.m_pressed != CaptionButton::None)
            {
                const auto _button = _caption.m_pressed;
                _caption.m_pressed = CaptionButton::None;
                ReleaseCapture();
                if (_button == ButtonAt(window, _point))
                {
                    const auto _command = _button == CaptionButton::Close      ? SC_CLOSE
                                          : _button == CaptionButton::Minimize ? SC_MINIMIZE
                                          : IsZoomed(window)                   ? SC_RESTORE
                                                                               : SC_MAXIMIZE;
                    SendMessageW(window, WM_SYSCOMMAND, _command, 0);
                }
                return 0;
            }
            if (_view && _view->m_docking.Busy())
            {
                FinishDrag(window, *_view, _float, _point);
            }
            return 0;
        case WM_LBUTTONDBLCLK:
            if (_view && !_view->m_menu.Open() && _view->m_docking.Begin(_point.x, _point.y))
            {
                const auto _panel = _view->m_docking.Dragged();
                _view->m_docking.End(true);
                if (_panel != Index{})
                {
                    if (_float)
                    {
                        _view->m_docking.Detach(_panel);
                        workspace->m_docking.Restore(_panel);
                        if (_view->m_docking.Panels().empty())
                        {
                            CloseFloating(*_float, false);
                        }
                        UpdateViews();
                    }
                    else
                    {
                        auto _screen = _point;
                        ClientToScreen(window, &_screen);
                        Detach(_panel, _screen, *_view);
                    }
                    return 0;
                }
            }
            [[fallthrough]];
        case WM_RBUTTONDOWN:
        case WM_LBUTTONDOWN:
        {
            if (!workspace || workspace->m_docking.Busy())
            {
                return 0;
            }
            const auto _x = GET_X_LPARAM(data);
            const auto _y = GET_Y_LPARAM(data);
            Command _command;
            if (message != WM_RBUTTONDOWN)
            {
                if (ButtonAt(window, _point) != CaptionButton::None)
                {
                    _caption.m_pressed = ButtonAt(window, _point);
                    SetCapture(window);
                    return 0;
                }
                if (!_float && workspace->m_menu.Press(workspace->m_tree, _x, _y, _command))
                {
                    if (_command.m_action != Action::None)
                    {
                        Dispatch(_command);
                    }
                    else
                    {
                        InvalidateRect(window, nullptr, FALSE);
                    }
                    return 0;
                }
                if (_view->m_docking.Begin(_x, _y))
                {
                    dragStart = _point;
                    SetCapture(window);
                    return 0;
                }
            }
            else if (workspace->m_menu.Open())
            {
                workspace->m_menu.Close(workspace->m_tree);
                InvalidateRect(window, nullptr, FALSE);
                return 0;
            }
            const auto _hit = _view->m_tree.HitTest(GET_X_LPARAM(data), GET_Y_LPARAM(data));
            auto* _state = _view->m_tree.Resolve(_hit);
            if (!_state || !_state->m_style.m_enabled)
            {
                return 0;
            }
            if (_hit == workspace->m_reload && message == WM_LBUTTONDOWN)
            {
                Dispatch({ Action::Reload });
            }
            else
            {
                _view->Activate(_hit, message == WM_RBUTTONDOWN);
                UpdateViews();
            }
            return 0;
        }
        case WM_PAINT:
        {
            PAINTSTRUCT _paint{};
            const auto _screen = BeginPaint(window, &_paint);
            bool _retry = false;
            try
            {
                if (_view && !_caption.m_failed && !IsIconic(window) && IsWindowVisible(window))
                {
                    if (!_caption.m_renderer)
                    {
                        _caption.m_renderer = std::make_unique<EditorRenderer>(window);
                    }
                    _view->Emit(_caption.m_commands);
                    EmitCaption(window, _caption);
                    _retry = !_caption.m_renderer->Draw(_screen, _caption.m_commands);
                }
            }
            catch (const std::exception& error)
            {
                _caption.m_failed = true;
                EndPaint(window, &_paint);
                MessageBoxA(window, error.what(), "Flint Editor rendering error", MB_ICONERROR);
                PostMessageW(window, WM_CLOSE, 0, 0);
                return 0;
            }
            EndPaint(window, &_paint);
            if (_retry && !IsRectEmpty(&_paint.rcPaint))
            {
                InvalidateRect(window, nullptr, FALSE);
            }
            return 0;
        }
        case WM_CLOSE:
            if (_float)
            {
                CloseFloating(*_float, true);
                return 0;
            }
            CloseAll();
            break;
        case WM_DESTROY:
            _caption.m_renderer.reset();
            if (!_float)
            {
                PostQuitMessage(0);
            }
            return 0;
        }
        return DefWindowProcW(window, message, key, data);
    }
}

HWND CreateEditorWindow(HINSTANCE instance)
{
    WNDCLASSW _type{};
    _type.style = CS_DBLCLKS;
    _type.hInstance = instance;
    _type.lpfnWndProc = Procedure;
    _type.lpszClassName = L"FlintEditor";
    _type.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    if (!RegisterClassW(&_type))
    {
        return nullptr;
    }

    const auto _window = CreateWindowW(_type.lpszClassName, L"Flint Editor", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT,
                                       CW_USEDEFAULT, 1280, 800, nullptr, nullptr, instance, nullptr);
    mainWindow = _window;
    if (_window && !Reload(_window))
    {
        DestroyWindow(_window);
        return nullptr;
    }
    return _window;
}
