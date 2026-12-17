#include "EditorHost.h"
#include "ShortcutPanel.h"
#include "Win32Shortcuts.h"
#include "Infrastructure/IO/TextFile.h"
#include "WorkspaceFile.h"
#include "Infrastructure/IO/ProjectFiles.h"
#include "Win32Renderer.h"
#include "Win32Text.h"
#include <algorithm>
#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>
#include <dwmapi.h>

namespace FlintEngine::Editor
{
    using namespace FlintEngine::UI;
    struct EditorHost::Impl
    {
        void (*onClosed)() = nullptr;
        SceneSession session = SceneSession::Empty();
        std::shared_ptr<Panels> panels = std::make_shared<Panels>();
        FlintEngine::IO::ProjectFiles files;
        Shortcuts shortcuts{ files };
        ShortcutPanel shortcutPanel{ shortcuts };
        std::unique_ptr<ProjectSession> project;
        std::unique_ptr<FlintEngine::Editor::Workspace> workspace;

        HWND mainWindow{};
        std::shared_ptr<const Definition> definition;
        static constexpr LONG captionButtonWidth = Docking::CaptionButtonWidth;
        enum class CaptionButton
        {
            None,
            Minimize,
            Maximize,
            Close
        };

        struct Caption
        {
            std::unique_ptr<EditorRenderer> renderer;
            DrawCommandBuffer commands;
            bool failed = false;
            CaptionButton hover = CaptionButton::None;
            CaptionButton pressed = CaptionButton::None;
            Index closePressed{};
            wchar_t highSurrogate = 0;
        };
        Caption mainCaption;

        struct Floating
        {
            HWND window{};
            Workspace view;
            Caption caption;
            std::vector<Index> titles;

            Floating(Index panel, Impl& host)
                : view(host.definition, host.session, host.panels)
            {
                view.docking.Isolate(panel);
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
            const auto _path = project ? project->File() : Path{};
            const bool _dirty = project && project->Dirty();
            workspace->SetProject(_path, _dirty);
            workspace->Refresh();
            Arrange(mainWindow, *workspace);
            for (const auto& item : floating)
            {
                item->view.SetProject(_path, _dirty);
                item->view.Refresh();
                Arrange(item->window, item->view);
                auto _panels = item->view.docking.Panels();
                if (_panels != item->titles)
                {
                    std::string _title;
                    for (auto panel : _panels)
                    {
                        if (!_title.empty())
                        {
                            _title += "  |  ";
                        }
                        _title += definition->Get(definition->elements[panel.value].text);
                    }
                    const auto _caption = ToWide(_title);
                    SetWindowTextW(item->window, _caption.c_str());
                    item->titles = std::move(_panels);
                }
            }
        }

        void CloseFloating(Floating& item, bool restore)
        {
            CancelPreview();
            if (restore)
            {
                for (auto panel : item.view.docking.Panels())
                {
                    workspace->docking.Restore(panel);
                }
            }
            const auto _window = item.window;
            DestroyWindow(_window);
            std::erase_if(floating, [=](const auto& entry) { return entry->window == _window; });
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

        RECT FloatingBounds(Index panel, POINT point, Workspace& source, HWND moving = nullptr)
        {
            const auto _bounds = source.tree.Bounds(panel);
            MONITORINFO _monitor{ sizeof(MONITORINFO) };
            GetMonitorInfoW(MonitorFromPoint(point, MONITOR_DEFAULTTONEAREST), &_monitor);
            const auto& _work = _monitor.rcWork;
            LONG _width = std::clamp(_bounds.width + 16, 360, 1000);
            LONG _height = std::clamp(_bounds.height + Docking::FloatingHeaderHeight, 320, 800);
            if (panel == shortcutPanel.Panel() && !_bounds.width)
            {
                _width = 1000;
                _height = 680;
            }
            RECT _frame{};
            if (moving && !IsZoomed(moving) && GetWindowRect(moving, &_frame))
            {
                _width = _frame.right - _frame.left;
                _height = _frame.bottom - _frame.top;
            }
            _width = std::min(_width, _work.right - _work.left);
            _height = std::min(_height, _work.bottom - _work.top);
            const auto _x = std::clamp(point.x - 60, _work.left, _work.right - _width);
            const auto _y = std::clamp(point.y - Docking::FloatingHeaderHeight / 2, _work.top, _work.bottom - _height);
            return { _x, _y, _x + _width, _y + _height };
        }

        HWND ghost{};
        Caption ghostCaption;
        HWND menuWindow{};
        Caption menuCaption;

        void HideMenu()
        {
            workspace->menu.Close(workspace->tree);
            if (menuWindow)
            {
                ShowWindow(menuWindow, SW_HIDE);
            }
            InvalidateRect(mainWindow, nullptr, FALSE);
            if (GetCapture() == mainWindow)
            {
                ReleaseCapture();
            }
        }

        void UpdateMenu()
        {
            auto& _menu = workspace->menu;
            const auto _header = _menu.ActiveHeader(workspace->tree);
            const auto _bounds = _menu.PopupBounds();
            if (!_bounds.height || !_bounds.width)
            {
                HideMenu();
                return;
            }

            POINT _origin{ _header.x, _header.y };
            ClientToScreen(mainWindow, &_origin);
            RECT _exclude{ _origin.x, _origin.y, _origin.x + _header.width, _origin.y + _header.height };
            POINT _anchor{ _origin.x, _exclude.bottom };
            SIZE _size{ _bounds.width, _bounds.height };
            RECT _popup{};
            if (!CalculatePopupWindowPosition(
                    &_anchor, &_size, TPM_LEFTALIGN | TPM_TOPALIGN | TPM_VERTICAL | TPM_WORKAREA, &_exclude, &_popup))
            {
                _popup.left = _anchor.x;
                _popup.top = _anchor.y;
            }
            // NOTE: The header can straddle monitors. Keep the entire menu on the anchor monitor.
            MONITORINFO _monitor{ sizeof(MONITORINFO) };
            if (!GetMonitorInfoW(MonitorFromRect(&_exclude, MONITOR_DEFAULTTONEAREST), &_monitor))
            {
                HideMenu();
                return;
            }
            const auto& _work = _monitor.rcWork;
            if (_popup.top + _size.cy > _work.bottom && _exclude.top - _size.cy >= _work.top)
            {
                _popup.top = _exclude.top - _size.cy;
            }
            const auto _x = std::clamp(_popup.left, _work.left, std::max(_work.left, _work.right - _size.cx));
            const auto _y = std::clamp(_popup.top, _work.top, std::max(_work.top, _work.bottom - _size.cy));
            if (!menuWindow)
            {
                menuWindow =
                    CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"FlintMenuPopup", L"Flint Menu", WS_POPUP, _x,
                                    _y, _size.cx, _size.cy, mainWindow, nullptr, GetModuleHandleW(nullptr), this);
                if (!menuWindow)
                {
                    HideMenu();
                    return;
                }
            }
            POINT _local{ _x, _y };
            ScreenToClient(mainWindow, &_local);
            _menu.PositionPopup(_local.x, _local.y);
            menuCaption.commands.source = definition;
            _menu.EmitPopup(menuCaption.commands, workspace->tree, shortcuts);
            SetWindowPos(menuWindow, HWND_TOP, _x, _y, _size.cx, _size.cy,
                         SWP_NOACTIVATE | (IsWindowVisible(mainWindow) ? SWP_SHOWWINDOW : 0));
            InvalidateRect(menuWindow, nullptr, FALSE);
            InvalidateRect(mainWindow, nullptr, FALSE);
            if (GetCapture() != mainWindow)
            {
                SetCapture(mainWindow);
            }
        }

        static LRESULT CALLBACK PopupProcedure(HWND window, UINT message, WPARAM key, LPARAM data)
        {
            if (message == WM_NCCREATE)
            {
                const auto* _create = reinterpret_cast<const CREATESTRUCTW*>(data);
                SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(_create->lpCreateParams));
            }
            auto* _host = reinterpret_cast<Impl*>(GetWindowLongPtrW(window, GWLP_USERDATA));
            return _host ? _host->HandlePopup(window, message, key, data) : DefWindowProcW(window, message, key, data);
        }

        LRESULT HandlePopup(HWND window, UINT message, WPARAM key, LPARAM data)
        {
            auto& _caption = window == menuWindow ? menuCaption : ghostCaption;
            if (message == WM_DESTROY)
            {
                _caption = {};
                if (window == menuWindow)
                {
                    menuWindow = nullptr;
                }
                return 0;
            }
            if (message != WM_PAINT)
            {
                return DefWindowProcW(window, message, key, data);
            }
            PAINTSTRUCT _paint{};
            BeginPaint(window, &_paint);
            bool _retry = false;
            try
            {
                if (!_caption.failed && IsWindowVisible(window))
                {
                    if (!_caption.renderer)
                    {
                        _caption.renderer = CreateWindowRenderer(window);
                    }
                    _retry = !_caption.renderer->Draw(_caption.commands);
                }
            }
            catch (const std::exception& error)
            {
                _caption.failed = true;
                OutputDebugStringA(error.what());
            }
            EndPaint(window, &_paint);
            if (_retry)
            {
                InvalidateRect(window, nullptr, FALSE);
            }
            return 0;
        }

        void ClearGhost()
        {
            if (ghost)
            {
                DestroyWindow(ghost);
                ghost = nullptr;
            }
        }

        void ShowGhost(Index panel, RECT bounds)
        {
            if (!ghost)
            {
                const auto _title = ToWide(definition->Get(definition->elements[panel.value].text));
                // NOTE: Mouse hit testing must reach the dock target underneath the preview.
                ghost = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
                                          L"FlintDetachPreview", _title.c_str(), WS_POPUP, 0, 0, 0, 0, mainWindow,
                                          nullptr, GetModuleHandleW(nullptr), this);
                if (!ghost)
                {
                    return;
                }
                SetLayeredWindowAttributes(ghost, 0, 162, LWA_ALPHA);
                auto& _buffer = ghostCaption.commands;
                _buffer.source = definition;
                const auto _w = static_cast<si4>(bounds.right - bounds.left);
                const auto _h = static_cast<si4>(bounds.bottom - bounds.top);
                const Rect _header{ 1, 1, _w - 2, Docking::FloatingHeaderHeight - 1 };
                const auto& _preview = workspace->tree.StyleOf("dragPreview");
                auto _border = _preview;
                _border.background = _preview.color;
                _buffer.Add({ 0, 0, _w, _h }, _border);
                _buffer.Add({ 1, 1, _w - 2, _h - 2 }, _preview);
                _buffer.Add(_header, workspace->tree.StyleOf("menubar"), definition->elements[panel.value].text);
            }
            SetWindowPos(ghost, HWND_TOP, bounds.left, bounds.top, bounds.right - bounds.left,
                         bounds.bottom - bounds.top, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        }

        void Detach(Index panel, POINT point, Workspace& source)
        {
            auto _item = std::make_unique<Floating>(panel, *this);
            const auto _r = FloatingBounds(panel, point, source);
            const auto _window =
                CreateWindowW(L"FlintEditor", L"Flint Editor", WS_OVERLAPPEDWINDOW, _r.left, _r.top, _r.right - _r.left,
                              _r.bottom - _r.top, mainWindow, nullptr, GetModuleHandleW(nullptr), _item.get());
            if (!_window)
            {
                return;
            }
            if (!source.docking.Detach(panel))
            {
                DestroyWindow(_window);
                return;
            }
            _item->window = _window;
            floating.push_back(std::move(_item));
            UpdateViews();
            if (IsWindowVisible(mainWindow))
            {
                ShowWindow(_window, SW_SHOW);
            }
        }

        struct Destination
        {
            HWND window{};
            Docking* dock{};
        };

        Destination preview;
        POINT dragStart{};

        void CancelPreview()
        {
            ClearGhost();
            if (preview.dock)
            {
                preview.dock->End(true);
                InvalidateRect(preview.window, nullptr, FALSE);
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
                GetWindowRect(item->window, &_frame);
                if (_visible ? _hit == item->window : PtInRect(&_frame, screen))
                {
                    return { item->window, &item->view.docking };
                }
            }
            RECT _frame{};
            GetWindowRect(mainWindow, &_frame);
            if (_visible ? _hit == mainWindow : PtInRect(&_frame, screen))
            {
                return { mainWindow, &workspace->docking };
            }
            return {};
        }

        void MoveDrag(HWND window, Workspace& view, POINT point)
        {
            auto& _source = view.docking;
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
            if (_target.window != preview.window)
            {
                CancelPreview();
            }
            const auto _cursor = _screen;
            if (_target.window == window)
            {
                _source.Move(point.x, point.y);
            }
            else
            {
                _source.Move(-1, -1);
                if (_target.dock)
                {
                    if (!preview.dock && _target.dock->BeginReturn(_panel))
                    {
                        preview = _target;
                    }
                    if (preview.dock)
                    {
                        ScreenToClient(preview.window, &_screen);
                        preview.dock->Move(_screen.x, _screen.y);
                        InvalidateRect(preview.window, nullptr, FALSE);
                    }
                }
            }
            const bool _single = window != mainWindow && _source.Panels().size() == 1;
            const bool _dock = _source.HasDrop() || (preview.dock && preview.dock->HasDrop());
            if (!_dock && (_single || _target.window != window))
            {
                ShowGhost(_panel, FloatingBounds(_panel, _cursor, view, _single ? window : nullptr));
            }
            else
            {
                ClearGhost();
            }
            InvalidateRect(window, nullptr, FALSE);
        }

        void FinishDrag(HWND window, Workspace& view, Floating* sourceWindow, POINT point)
        {
            MoveDrag(window, view, point);
            auto& _source = view.docking;
            const auto _panel = _source.Dragged();
            const bool _transfer = preview.dock && preview.dock->HasDrop();
            RECT _client{};
            GetClientRect(window, &_client);
            const bool _outside = _panel != Index{} && !PtInRect(&_client, point);
            _source.End(_outside || preview.dock);
            if (_transfer && _source.Detach(_panel))
            {
                preview.dock->End(false);
                preview = {};
            }
            RECT _bounds{};
            const bool _float = !_transfer && ghost && GetWindowRect(ghost, &_bounds);
            CancelPreview();
            ReleaseCapture();
            if (_float && sourceWindow && _source.Panels().size() == 1)
            {
                if (IsZoomed(window))
                {
                    ShowWindow(window, SW_RESTORE);
                }
                SetWindowPos(window, HWND_TOP, _bounds.left, _bounds.top, _bounds.right - _bounds.left,
                             _bounds.bottom - _bounds.top, SWP_NOACTIVATE);
            }
            else if (_float)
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
                auto _next = std::make_unique<Workspace>(_def, session, panels);
                panels->Log(Utf8Text("Editor layouts loaded"));
                CloseAll();
                definition = _def;
                workspace = std::move(_next);
                shortcutPanel.Refresh(workspace->menu, *definition);
                workspace->docking.Detach(shortcutPanel.Panel());
                UpdateViews();
                return true;
            }
            catch (const std::exception& error)
            {
                panels->Log(Utf8Text("Layout reload failed"), true);
                MessageBoxA(window, error.what(), "Workspace.ui", MB_ICONERROR);
                return false;
            }
        }

        bool Checkpoint()
        {
            KillTimer(mainWindow, 1);
            try
            {
                if (project)
                {
                    project->Checkpoint();
                }
                return true;
            }
            catch (const std::exception& error)
            {
                MessageBoxA(mainWindow, error.what(), "Could not back up changes. Use Save As.", MB_ICONERROR);
                return false;
            }
        }

        void ProjectCommand(Action action)
        {
            if (!project)
            {
                return;
            }
            if (action == Action::CloseProject)
            {
                project->Open({});
                return;
            }
            if (action == Action::SaveProject && !project->File().Empty())
            {
                project->Save(project->File());
                panels->Log(Utf8Text("Saved project"));
                return;
            }

            const bool _open = action == Action::OpenProject;
            const bool _create = action == Action::NewProject;
            std::wstring _path(32768, L'\0');
            OPENFILENAMEW _dialog{ sizeof(OPENFILENAMEW) };
            _dialog.hwndOwner = mainWindow;
            _dialog.lpstrFile = _path.data();
            _dialog.nMaxFile = static_cast<DWORD>(_path.size());
            _dialog.lpstrTitle = _open ? L"Open Project" : _create ? L"New Project" : L"Save Project As";
            _dialog.lpstrFilter = L"Flint Project (*.flint)\0*.flint\0";
            _dialog.lpstrDefExt = L"flint";
            _dialog.Flags = OFN_EXPLORER | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST |
                            (_open     ? OFN_FILEMUSTEXIST
                             : _create ? 0
                                       : OFN_OVERWRITEPROMPT);
            if (!(_open ? GetOpenFileNameW(&_dialog) : GetSaveFileNameW(&_dialog)))
            {
                if (CommDlgExtendedError())
                {
                    throw std::runtime_error("Could not open the project dialog");
                }
                return;
            }
            const auto _file = Path::FromNative(_path.c_str());
            if (_wcsicmp(_file.Native().extension().c_str(), L".flint") != 0)
            {
                throw std::runtime_error("Choose a .flint project file");
            }
            if (_open)
            {
                project->Open(_file);
            }
            else
            {
                project->Save(_file, _create);
                panels->Log(Utf8Text(_create ? "Created project" : "Saved project"));
            }
        }

        void Dispatch(Command command)
        {
            HideMenu();
            if (command.action == Action::NewProject || command.action == Action::OpenProject ||
                command.action == Action::SaveProject || command.action == Action::SaveAs ||
                command.action == Action::CloseProject)
            {
                try
                {
                    const auto _previous = project ? project->File() : Path{};
                    ProjectCommand(command.action);
                    if (project && _previous != project->File())
                    {
                        try
                        {
                            shortcuts.SetProject(project->File());
                        }
                        catch (const std::exception& error)
                        {
                            MessageBoxA(mainWindow, error.what(), "Could not load project shortcuts", MB_ICONWARNING);
                        }
                        shortcutPanel.Refresh(workspace->menu, *definition);
                    }
                }
                catch (const std::exception& error)
                {
                    panels->Log(Utf8Text("Project operation failed"), true);
                    MessageBoxA(mainWindow, error.what(), "Flint Project", MB_ICONERROR);
                }
            }
            else if (command.action == Action::Reload)
            {
                Reload(mainWindow);
            }
            else if (command.action == Action::Exit)
            {
                PostMessageW(mainWindow, WM_CLOSE, 0, 0);
            }
            else
            {
                if (command.action == Action::ResetLayout)
                {
                    CloseAll();
                }
                const bool _shortcuts = command.action == Action::EditShortcuts;
                if (_shortcuts)
                {
                    command = { Action::ShowPanel, shortcutPanel.Panel() };
                }
                if (command.action == Action::ShowPanel)
                {
                    for (const auto& item : floating)
                    {
                        if (item->view.docking.Select(command.panel))
                        {
                            Arrange(item->window, item->view);
                            ShowWindow(item->window, IsIconic(item->window) ? SW_RESTORE : SW_SHOW);
                            SetForegroundWindow(item->window);
                            return;
                        }
                    }
                }
                if (_shortcuts && command.panel != Index{} && !workspace->docking.Select(command.panel))
                {
                    workspace->docking.Restore(command.panel);
                    RECT _frame{};
                    GetWindowRect(mainWindow, &_frame);
                    POINT _anchor{ (_frame.left + _frame.right) / 2 - 440, (_frame.top + _frame.bottom) / 2 - 322 };
                    Detach(command.panel, _anchor, *workspace);
                }
                else
                {
                    workspace->Execute(command);
                }
                if (command.action == Action::ResetLayout)
                {
                    workspace->docking.Detach(shortcutPanel.Panel());
                }
                SetTimer(mainWindow, 1, 600, nullptr);
            }
            UpdateViews();
        }

        si4 CaptionHeight(HWND window)
        {
            return window == mainWindow && workspace ? workspace->menu.HeaderHeight(workspace->tree)
                                                         : Docking::FloatingHeaderHeight;
        }

        CaptionButton ButtonAt(HWND window, POINT point)
        {
            RECT _client{};
            GetClientRect(window, &_client);
            if (!PtInRect(&_client, point) || point.y >= CaptionHeight(window))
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
            if (point.y < CaptionHeight(window) && ButtonAt(window, point) == CaptionButton::None)
            {
                if (view && (floatingWindow ? view->docking.TabAt(point.x, point.y) ||
                                                  view->docking.HorizontalDivider(point.x, point.y).has_value()
                                            : view->menu.HeaderAt(view->tree, point.x, point.y)))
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
            const auto& _caption = workspace->tree.StyleOf("caption");
            const auto _icon = _caption.color;
            auto& _commands = item.commands.commands;
            const auto _stroke = [&](si4 x, si4 y, si4 width, si4 height)
            { _commands.emplace_back(DrawRectangle{ { x, y, width, height }, _icon }); };
            for (auto button : { CaptionButton::Minimize, CaptionButton::Maximize, CaptionButton::Close })
            {
                const auto _left =
                    static_cast<si4>(_client.right - (4 - static_cast<LONG>(button)) * captionButtonWidth);
                if (button == item.hover)
                {
                    item.commands.Add({ _left, 0, captionButtonWidth, CaptionHeight(window) },
                                      button == CaptionButton::Close ? workspace->tree.StyleOf("captionClose") : _caption);
                }
                const si4 _x = _left + captionButtonWidth / 2;
                const auto _y = CaptionHeight(window) / 2;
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

        static LRESULT CALLBACK Procedure(HWND window, UINT message, WPARAM key, LPARAM data)
        {
            if (message == WM_NCCREATE)
            {
                const auto* _create = reinterpret_cast<const CREATESTRUCTW*>(data);
                // NOTE: Owned windows share the host and keep their own floating view in the extra slot.
                const auto _host = _create->hwndParent ? GetWindowLongPtrW(_create->hwndParent, GWLP_USERDATA)
                                                       : reinterpret_cast<LONG_PTR>(_create->lpCreateParams);
                SetWindowLongPtrW(window, GWLP_USERDATA, _host);
                if (_create->hwndParent)
                {
                    SetWindowLongPtrW(window, 0, reinterpret_cast<LONG_PTR>(_create->lpCreateParams));
                }
            }
            auto* _host = reinterpret_cast<Impl*>(GetWindowLongPtrW(window, GWLP_USERDATA));
            return _host ? _host->HandleWindow(window, message, key, data) : DefWindowProcW(window, message, key, data);
        }

        LRESULT HandleWindow(HWND window, UINT message, WPARAM key, LPARAM data)
        {
            auto* _float = reinterpret_cast<Floating*>(GetWindowLongPtrW(window, 0));
            auto* _view = _float ? &_float->view : workspace.get();
            auto& _caption = _float ? _float->caption : mainCaption;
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
                _limits.ptMinTrackSize = mainWindow && window != mainWindow ? POINT{ 350, 140 } : POINT{ 560, 320 };
                return 0;
            }
            case WM_NCHITTEST:
                return FrameHit(window, _point, _view, _float != nullptr);
            case WM_NCACTIVATE:
                return DefWindowProcW(window, message, key, -1);
            case WM_MOVE:
            case WM_SIZE:
                if (!_float && workspace && workspace->menu.Open())
                {
                    HideMenu();
                }
                if (message == WM_SIZE && _view)
                {
                    Arrange(window, *_view);
                }
                return 0;
            case WM_CANCELMODE:
            case WM_KILLFOCUS:
            case WM_CAPTURECHANGED:
                if (_view && _view->Editing() && message != WM_CAPTURECHANGED)
                {
                    _caption.highSurrogate = 0;
                    _view->EndEdit(false);
                    InvalidateRect(window, nullptr, FALSE);
                }
                if (workspace)
                {
                    shortcutPanel.Cancel();
                    _caption.pressed = CaptionButton::None;
                    _caption.closePressed = {};
                    _view->docking.HoverClose({});
                    CancelPreview();
                    _view->docking.End(true);
                    if (workspace->menu.Open())
                    {
                        HideMenu();
                    }
                    if (GetCapture() == window)
                    {
                        ReleaseCapture();
                    }
                    Arrange(window, *_view);
                }
                return 0;
            case WM_SETCURSOR:
                if (_view && LOWORD(data) == HTCLIENT && !workspace->menu.Open())
                {
                    POINT _cursor{};
                    GetCursorPos(&_cursor);
                    ScreenToClient(window, &_cursor);
                    if (const auto _axis = _view->docking.HorizontalDivider(_cursor.x, _cursor.y))
                    {
                        SetCursor(LoadCursorW(nullptr, *_axis ? IDC_SIZEWE : IDC_SIZENS));
                        return TRUE;
                    }
                }
                break;
            case WM_CHAR:
                if (_view && _view->Editing())
                {
                    if (key == VK_BACK)
                    {
                        _view->Backspace();
                    }
                    else if (key >= 32 && key != 127)
                    {
                        if (IS_HIGH_SURROGATE(key))
                        {
                            _caption.highSurrogate = static_cast<wchar_t>(key);
                            return 0;
                        }
                        const wchar_t _units[]{ _caption.highSurrogate, static_cast<wchar_t>(key) };
                        const bool _pair = _caption.highSurrogate && IS_LOW_SURROGATE(key);
                        _caption.highSurrogate = 0;
                        char _bytes[4]{};
                        const auto _count = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, _units + (_pair ? 0 : 1),
                                                                 _pair ? 2 : 1, _bytes, 4, nullptr, nullptr);
                        if (_count)
                        {
                            _view->Input(Utf8Text(std::string(_bytes, _count)));
                        }
                    }
                    InvalidateRect(window, nullptr, FALSE);
                    return 0;
                }
                break;
            case WM_XBUTTONUP:
                return TRUE;
            case WM_XBUTTONDOWN:
            case WM_XBUTTONDBLCLK:
                key = GET_XBUTTON_WPARAM(key) == XBUTTON1 ? VK_XBUTTON1 : VK_XBUTTON2;
                [[fallthrough]];
            case WM_SYSKEYDOWN:
                if (message == WM_SYSKEYDOWN && key != VK_F10 &&
                    (key == VK_F4 || (!shortcutPanel.Recording() && ShortcutKey(key).Empty())))
                {
                    break;
                }
                [[fallthrough]];
            case WM_KEYDOWN:
            {
                const auto _handled = message == WM_XBUTTONDOWN || message == WM_XBUTTONDBLCLK ? TRUE : 0;
                if (!workspace)
                {
                    return _handled;
                }
                if (_view->Editing())
                {
                    if (key == VK_ESCAPE || key == VK_RETURN)
                    {
                        _caption.highSurrogate = 0;
                        _view->EndEdit(key == VK_RETURN);
                        SetTimer(mainWindow, 1, 600, nullptr);
                        UpdateViews();
                    }
                    return _handled;
                }
                if (shortcutPanel.Recording() && shortcutPanel.Bounds(_view->tree).height)
                {
                    if (key == VK_ESCAPE)
                    {
                        shortcutPanel.Cancel();
                    }
                    else if (key != VK_CONTROL && key != VK_MENU && key != VK_SHIFT)
                    {
                        shortcutPanel.Record(ShortcutKey(key), key == VK_DELETE, key == VK_BACK);
                    }
                    InvalidateRect(window, nullptr, FALSE);
                    return _handled;
                }
                if (key == VK_ESCAPE)
                {
                    SendMessageW(window, WM_CANCELMODE, 0, 0);
                }
                else if (!workspace->docking.Busy() && !_view->docking.Busy())
                {
                    auto& _menu = workspace->menu;
                    if (!_float && (key == VK_F10 || (_menu.Open() && key >= VK_LEFT && key <= VK_DOWN)))
                    {
                        _menu.Navigate(workspace->tree, (key == VK_RIGHT) - (key == VK_LEFT),
                                       (key == VK_DOWN) - (key == VK_UP));
                        UpdateMenu();
                    }
                    else if (_menu.Open() && key == VK_RETURN)
                    {
                        Dispatch(_menu.Accept(workspace->tree));
                    }
                    else
                    {
                        const auto _command = _menu.Lookup(shortcuts, ShortcutKey(key));
                        if (_command.action != Action::None)
                        {
                            Dispatch(_command);
                        }
                        else if (message == WM_SYSKEYDOWN)
                        {
                            return DefWindowProcW(window, message, key, data);
                        }
                    }
                }
                return _handled;
            }
            case WM_MOUSEWHEEL:
                if (_view && !_view->docking.Busy() && !workspace->menu.Open())
                {
                    auto _cursor = _point;
                    ScreenToClient(window, &_cursor);
                    const auto _delta = GET_WHEEL_DELTA_WPARAM(key);
                    if (panels->Scroll(_view->tree, _cursor.x, _cursor.y, _delta > 0 ? -3 : 3, session) ||
                        shortcutPanel.Scroll(_view->tree, _cursor.x, _cursor.y, _delta > 0 ? -3 : 3) ||
                        _view->history.Scroll(_cursor.x, _cursor.y, _delta > 0 ? -3 : 3))
                    {
                        InvalidateRect(window, nullptr, FALSE);
                        return 0;
                    }
                }
                break;
            case WM_MOUSELEAVE:
                _caption.hover = CaptionButton::None;
                if (_view)
                {
                    _view->docking.HoverClose({});
                }
                InvalidateRect(window, nullptr, FALSE);
                return 0;
            case WM_MOUSEMOVE:
                if (_view && !_view->docking.Busy())
                {
                    const auto _hover = ButtonAt(window, _point);
                    auto& _dock = _view->docking;
                    const auto _close = workspace->menu.Open() ? Index{} : _dock.CloseAt(_point.x, _point.y);
                    if (_dock.HoverClose(_close) || _hover != _caption.hover)
                    {
                        _caption.hover = _hover;
                        TRACKMOUSEEVENT _track{ sizeof(TRACKMOUSEEVENT), TME_LEAVE, window, 0 };
                        TrackMouseEvent(&_track);
                        InvalidateRect(window, nullptr, FALSE);
                    }
                }
                if (_view && _view->docking.Busy())
                {
                    MoveDrag(window, *_view, _point);
                }
                else if (!_float && workspace && workspace->menu.Open())
                {
                    if (workspace->menu.Move(workspace->tree, _point.x, _point.y))
                    {
                        UpdateMenu();
                    }
                }
                return 0;
            case WM_LBUTTONUP:
                if (_view && _caption.closePressed != Index{})
                {
                    const auto _panel = _caption.closePressed;
                    _caption.closePressed = {};
                    auto& _dock = _view->docking;
                    const bool _close = _dock.CloseAt(_point.x, _point.y) == _panel;
                    ReleaseCapture();
                    if (_close && _dock.Detach(_panel))
                    {
                        if (_float && _dock.Panels().empty())
                        {
                            CloseFloating(*_float, false);
                        }
                        UpdateViews();
                    }
                    return 0;
                }
                if (_caption.pressed != CaptionButton::None)
                {
                    const auto _button = _caption.pressed;
                    _caption.pressed = CaptionButton::None;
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
                if (_view && _view->docking.Busy())
                {
                    FinishDrag(window, *_view, _float, _point);
                }
                return 0;
            case WM_LBUTTONDBLCLK:
                if (_view && !_view->menu.Open() && _view->docking.Begin(_point.x, _point.y))
                {
                    const auto _panel = _view->docking.Dragged();
                    _view->docking.End(true);
                    if (_panel != Index{})
                    {
                        if (_float)
                        {
                            _view->docking.Detach(_panel);
                            workspace->docking.Restore(_panel);
                            if (_view->docking.Panels().empty())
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
                if (!workspace || workspace->docking.Busy())
                {
                    return 0;
                }
                if (shortcutPanel.Recording())
                {
                    shortcutPanel.Cancel();
                    InvalidateRect(window, nullptr, FALSE);
                }
                if (_view->Editing())
                {
                    _view->EndEdit(true);
                    _caption.highSurrogate = 0;
                    SetTimer(mainWindow, 1, 600, nullptr);
                    UpdateViews();
                }
                const auto _x = GET_X_LPARAM(data);
                const auto _y = GET_Y_LPARAM(data);
                Command _command;
                if (message != WM_RBUTTONDOWN)
                {
                    if (!workspace->menu.Open() && ButtonAt(window, _point) != CaptionButton::None)
                    {
                        _caption.pressed = ButtonAt(window, _point);
                        SetCapture(window);
                        return 0;
                    }
                    if (!_float && workspace->menu.Press(workspace->tree, _x, _y, _command))
                    {
                        if (_command.action != Action::None)
                        {
                            Dispatch(_command);
                        }
                        else
                        {
                            UpdateMenu();
                        }
                        return 0;
                    }
                    if (const auto _panel = _view->docking.CloseAt(_x, _y); _panel != Index{})
                    {
                        _caption.closePressed = _panel;
                        SetCapture(window);
                        return 0;
                    }
                    if (_view->docking.Begin(_x, _y))
                    {
                        dragStart = _point;
                        SetCapture(window);
                        return 0;
                    }
                }
                else if (workspace->menu.Open())
                {
                    HideMenu();
                    return 0;
                }
                if (shortcutPanel.Press(_view->tree, _x, _y, message == WM_RBUTTONDOWN))
                {
                    InvalidateRect(window, nullptr, FALSE);
                    return 0;
                }
                const auto _hit = _view->tree.HitTest(GET_X_LPARAM(data), GET_Y_LPARAM(data));
                auto* _state = _view->tree.Resolve(_hit);
                if (!_state || !_state->style.enabled)
                {
                    return 0;
                }
                if (message != WM_LBUTTONDOWN ||
                    (!panels->Press(_view->tree, _x, _y, session) && !_view->history.Seek(_x, _y, session) &&
                     !((key & MK_SHIFT) && _view->BeginEdit(_hit))))
                {
                    _view->Activate(_hit, message == WM_RBUTTONDOWN);
                }
                SetTimer(mainWindow, 1, 600, nullptr);
                UpdateViews();
                return 0;
            }
            case WM_PAINT:
            {
                PAINTSTRUCT _paint{};
                BeginPaint(window, &_paint);
                bool _retry = false;
                try
                {
                    if (_view && !_caption.failed && !IsIconic(window) && IsWindowVisible(window))
                    {
                        if (!_caption.renderer)
                        {
                            _caption.renderer = CreateWindowRenderer(window);
                        }
                        _view->Emit(_caption.commands, &shortcutPanel);
                        EmitCaption(window, _caption);
                        _retry = !_caption.renderer->Draw(_caption.commands);
                    }
                }
                catch (const std::exception& error)
                {
                    _caption.failed = true;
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
            case WM_TIMER:
                if (window == mainWindow && key == 1)
                {
                    Checkpoint();
                    return 0;
                }
                break;
            case WM_CLOSE:
                if (_float)
                {
                    CloseFloating(*_float, true);
                    return 0;
                }
                if (!Checkpoint())
                {
                    return 0;
                }
                CloseAll();
                break;
            case WM_DESTROY:
                _caption.renderer.reset();
                if (!_float)
                {
                    mainWindow = nullptr;
                    if (onClosed)
                    {
                        onClosed();
                    }
                }
                return 0;
            }
            return DefWindowProcW(window, message, key, data);
        }

        bool InitializeProjects()
        {
            try
            {
                project = std::make_unique<ProjectSession>(session, files,
                                                             FlintEngine::IO::ProjectFiles::RecoveryDirectory());
                return true;
            }
            catch (const std::exception& error)
            {
                MessageBoxA(nullptr, error.what(), "Flint Project Recovery", MB_ICONERROR);
                return false;
            }
        }

        HWND CreateWindowHandle(HINSTANCE instance)
        {
            if (mainWindow)
            {
                return mainWindow;
            }
            try
            {
                const auto _settings = FlintEngine::IO::ExecutableDirectory().Join(Utf8Text("Settings"));
                shortcuts.Initialize(PersonalShortcutPath(_settings), _settings.Join(Utf8Text("Shortcuts.cfg")));
            }
            catch (const std::exception& error)
            {
                MessageBoxA(nullptr, error.what(), "Could not load shortcuts", MB_ICONWARNING);
            }
            WNDCLASSW _type{};
            _type.hInstance = instance;
            _type.lpfnWndProc = PopupProcedure;
            _type.lpszClassName = L"FlintDetachPreview";
            if (!RegisterClassW(&_type) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
            {
                return nullptr;
            }
            _type.hCursor = LoadCursorW(nullptr, IDC_ARROW);
            _type.lpszClassName = L"FlintMenuPopup";
            if (!RegisterClassW(&_type) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
            {
                return nullptr;
            }
            _type.cbWndExtra = sizeof(LONG_PTR);
            _type.style = CS_DBLCLKS;
            _type.lpfnWndProc = Procedure;
            _type.lpszClassName = L"FlintEditor";
            _type.hCursor = LoadCursorW(nullptr, IDC_ARROW);
            if (!RegisterClassW(&_type) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
            {
                return nullptr;
            }

            const auto _window = CreateWindowW(_type.lpszClassName, L"Flint Editor", WS_OVERLAPPEDWINDOW, CW_USEDEFAULT,
                                               CW_USEDEFAULT, 1280, 800, nullptr, nullptr, instance, this);
            mainWindow = _window;
            if (_window && !Reload(_window))
            {
                DestroyWindow(_window);
                return nullptr;
            }
            return _window;
        }
    };

    EditorHost::EditorHost(void (*onClosed)())
        : m_impl(std::make_unique<Impl>())
    {
        m_impl->onClosed = onClosed;
    }

    EditorHost::~EditorHost()
    {
        if (m_impl->mainWindow)
        {
            DestroyWindow(m_impl->mainWindow);
        }
    }

    bool EditorHost::InitializeProjects()
    {
        return m_impl->InitializeProjects();
    }

    HWND EditorHost::CreateWindowHandle(HINSTANCE instance)
    {
        return m_impl->CreateWindowHandle(instance);
    }
}
