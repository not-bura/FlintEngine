#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Filesystem.h"
#include "Domain/Std/Math.h"
#include "Domain/Std/Memory.h"
#include "Domain/Std/Text.h"
#include "Domain/Std/Values.h"

#include "Layout.h"
#include "EditorHost.h"
#include "VulkanViewport.h"
#include "ShortcutPanel.h"
#include "Win32Shortcuts.h"
#include "Infrastructure/IO/TextFile.h"
#include "WorkspaceFile.h"
#include "Infrastructure/IO/ProjectFiles.h"
#include "Win32Renderer.h"
#include "Win32Text.h"
#include <algorithm>
#include <cstring>
#include <windows.h>
#include <windowsx.h>
#include <commdlg.h>
#include <dwmapi.h>
#include "PackagePanel.h"

namespace FlintEngine::Editor
{
    using namespace FlintEngine::UI;
    struct EditorHost::Impl
    {
        void (*onClosed)() = nullptr;
        FlintStd::function<void(PlaybackCommand)> onPlayback;
        SceneSession session = SceneSession::Empty();
        ScenePlayback playback;
        ULONGLONG lastFrame = 0;
        FlintStd::shared_ptr<Panels> panels = FlintStd::make_shared<Panels>();
        FlintEngine::IO::ProjectFiles files;
        FlintStd::map<std::filesystem::path, Path> manifests;
        Shortcuts shortcuts{ files };
        PackagePanel packages;
        ShortcutPanel shortcutPanel{ shortcuts };
        FlintStd::unique_ptr<ProjectSession> project;
        FlintStd::unique_ptr<FlintEngine::Editor::Workspace> workspace;

        struct ProjectTab
        {
            FlintStd::shared_ptr<const UTF8Text> title;
            si4 width = 0;
            Rect bounds{ 0, 0, 0, 0 };
        };
        FlintEngine::List<ProjectTab> projectTabs;
        FlintStd::unique_ptr<TextRasterizer> tabText;

        struct BuildSettings
        {
            bool android = false;
            bool simple = false;
            ui4 graphics = 0;
            ui4 androidMode = 0;
            ui4 mode = 0;
            HANDLE process = nullptr;
            UTF8String status = "Ready";
            UTF8String target;

            ~BuildSettings()
            {
                if (process)
                {
                    CloseHandle(process);
                }
            }

            UTF8String Graphics() const
            {
                constexpr const char* APIS[]{ "Vulkan", "DirectX", "OpenGL" };
                return android ? "GLES" : APIS[graphics];
            }

            UTF8String Output() const
            {
                auto _path = Profile() + "/" + Mode();
                if (!android && graphics)
                {
                    _path += "/" + Graphics();
                }
                return _path;
            }

            UTF8String Profile() const
            {
                return android ? "Android" : simple ? "2D" : "Scene";
            }

            UTF8String Mode() const
            {
                constexpr const char* MODES[]{ "Interpreter", "JIT", "AOT", "Off" };
                return MODES[android ? androidMode : mode];
            }

            bool Change(UTF8StringView id)
            {
                if (id == "buildPlatform")
                {
                    android = !android;
                }
                else if (id == "buildGraphics" && !android)
                {
                    graphics = (graphics + 1) % 3;
                }
                else if (id == "buildProfile" && !android)
                {
                    simple = !simple;
                    mode = simple ? 3 : 0;
                }
                else if (id == "buildMode" && android)
                {
                    androidMode = androidMode == 0 ? 2 : (androidMode + 1) % 4;
                }
                else if (id == "buildMode")
                {
                    mode = (mode + 1) % (simple ? 4 : 3);
                }
                else
                {
                    return false;
                }
                status = "Ready";
                return true;
            }
        } build;

        HWND mainWindow = nullptr;
        FlintStd::shared_ptr<const Definition> definition;
        static constexpr UINT ARRANGE_AFTER_PRESS = WM_APP + 1;
        static constexpr LONG CAPTION_BUTTON_WIDTH = Docking::CAPTION_BUTTON_WIDTH;
        enum class CaptionButton
        {
            None,
            Minimize,
            Maximize,
            Close
        };

        struct Caption
        {
            FlintStd::map<ui4, FlintStd::unique_ptr<VulkanViewport>> viewports;
            FlintStd::unique_ptr<EditorRenderer> renderer;
            DrawCommandBuffer commands;
            FlintStd::weak_ptr<Terminal> terminal;
            FlintStd::optional<ScrollBar> scrollDrag;
            si4 grabOffset = 0;
            bool failed = false;
            CaptionButton hover = CaptionButton::None;
            CaptionButton pressed = CaptionButton::None;
            wchar_t highSurrogate = 0;
        };
        Caption mainCaption;

        struct Floating
        {
            HWND window = nullptr;
            Workspace view;
            Caption caption;
            FlintEngine::List<Index> titles;

            Floating(Index panel, Impl& host)
                : view(host.definition, host.playback.Current(host.session), host.panels, host.workspace->catalog)
            {
                host.MeasureTabs(view, *host.definition);
                view.docking.Isolate(panel);
            }
        };
        FlintEngine::List<FlintStd::unique_ptr<Floating>> floating;

        void ArrangeProjects(const Tree& tree)
        {
            auto _area = tree.BoundsOf("projectTabs");
            const bool _empty = !project || (project->Count() == 1 && project->File().Empty() && !session.Active());
            projectTabs.resize(_empty ? 0 : project->Count());
            si8 _total = 0;
            for (size i = 0; i < projectTabs.size(); ++i)
            {
                auto& _tab = projectTabs[i];
                const auto& _file = project->File(i);
                const bool _dirty = project->Dirty(i);
                auto _name = _file.Empty() ? UTF8Text("Untitled") : _file.Stem();
                if (_dirty)
                {
                    _name = _name + UTF8Text(" *");
                }
                if (!_tab.title || *_tab.title != _name)
                {
                    _tab.title = FlintStd::make_shared<const UTF8Text>(FlintStd::move(_name));
                    _tab.width = tabText->Rasterize(_tab.title->View(), 1024).width + 24;
                }
                _total += _tab.width;
            }
            for (auto& tab : projectTabs)
            {
                const auto _width = _total <= _area.width
                                        ? tab.width
                                        : static_cast<si4>(_area.width * static_cast<si8>(tab.width) / _total);
                tab.bounds = { _area.x, _area.y, _width, _area.height };
                _area.x += _width;
                _area.width -= _width;
                _total -= tab.width;
            }
        }

        void EmitProjects(DrawCommandBuffer& buffer, const Tree& tree) const
        {
            for (size i = 0; i < projectTabs.size(); ++i)
            {
                const auto& _tab = projectTabs[i];
                const bool _active = i == project->ActiveTab();
                buffer.Add(_tab.bounds, tree.StyleOf(_active ? "dockTabActive" : "dockTab"), _tab.title);
                if (_active)
                {
                    auto _line = _tab.bounds;
                    _line.height = FlintStd::min(_line.height, Docking::ACCENT_HEIGHT);
                    buffer.Add(_line, tree.StyleOf("dockAccent"));
                }
            }
        }

        FlintStd::shared_ptr<const Definition> projectView;

        void LoadProjectView(bool switching)
        {
            if (switching)
            {
                projectView.reset();
            }
            if (!project || project->File().Empty())
            {
                return;
            }
            try
            {
                const auto _path = ProjectFile().Parent().Join(UTF8Text("Main.fview"));
                projectView = files.Exists(_path) ? LoadLayout(_path) : nullptr;
            }
            catch (const FlintStd::exception& error)
            {
                panels->Log(UTF8Text(UTF8String("Main.fview: ") + error.what()), true);
            }
            if (projectView)
            {
                ShowPreviewPanel();
            }
        }

        void ShowPreviewPanel()
        {
            const auto _select = [this](Workspace& view)
            {
                for (auto panel : view.docking.Panels())
                {
                    const auto _type = view.docking.TypeOf(panel);
                    if (definition->Get(definition->elements[_type.value].id) == "preview" && view.docking.Select(panel))
                    {
                        return true;
                    }
                }
                return false;
            };
            if (_select(*workspace))
            {
                return;
            }
            for (auto& item : floating)
            {
                if (_select(item->view))
                {
                    ShowWindow(item->window, SW_RESTORE);
                    return;
                }
            }
            for (auto panel : workspace->docking.AllPanels())
            {
                if (definition->Get(definition->elements[panel.value].id) == "preview")
                {
                    workspace->docking.Restore(panel);
                    workspace->docking.Select(panel);
                    return;
                }
            }
        }

        void SyncViewports(HWND window, Workspace& view, Caption& caption)
        {
            const auto _panels = view.docking.Panels();
            FlintStd::erase_if(caption.viewports, [&](const auto& entry)
                          { return FlintStd::ranges::find(_panels, Index{ entry.first }) == _panels.end(); });
            for (auto panel : _panels)
            {
                const auto _type = view.docking.TypeOf(panel);
                const auto _id = definition->Get(definition->elements[_type.value].id);
                const bool _isPreview = _id == "preview";
                if (!_isPreview && _id != "scene")
                {
                    continue;
                }
                const auto _bounds = view.ViewportBounds(panel, _isPreview);
                auto& _viewport = caption.viewports[panel.value];
                if (!_viewport && _bounds.width > 0 && _bounds.height > 0 && session.Active())
                {
                    _viewport = FlintStd::make_unique<VulkanViewport>(
                        window, _isPreview,
                        [this](size index)
                        {
                            auto& _scene = playback.Current(session);
                            if (_scene.Active() && index < _scene.Objects().size())
                            {
                                _scene.Select(index);
                                UpdateViews();
                            }
                        },
                        [this](const UTF8Text& error) { panels->Log(error); });
                }
                if (_viewport)
                {
                    _viewport->Sync(_bounds, session, playback, _isPreview ? projectView : nullptr);
                    _viewport->RevealDropOutline(view.docking.DropPreview());
                }
            }
        }

        void RefreshBuild(Tree& tree)
        {
            for (ui4 i = 0; i < definition->elements.size(); ++i)
            {
                const auto _id = definition->Get(definition->elements[i].id);
                if (!_id.starts_with("build"))
                {
                    continue;
                }
                auto& _state = *tree.Resolve(tree.Handle({ i }));
                const auto _set = [&](UTF8String text)
                {
                    _state.text = FlintStd::make_shared<const UTF8Text>(FlintStd::move(text));
                };
                if (_id == "buildStart")
                {
                    _set(build.process ? "Building..." : "Build");
                }
                else if (_id == "buildPlatform")
                {
                    _set(build.android ? "Android / Debug APK" : "Windows x64 / Release");
                }
                else if (_id == "buildGraphics")
                {
                    _set(build.android ? "OpenGL ES 3.0" : build.graphics == 1 ? "DirectX 11" : build.Graphics());
                }
                else if (_id == "buildProfile")
                {
                    _set(build.Profile());
                }
                else if (_id == "buildMode")
                {
                    _set(build.Mode());
                }
                else if (_id == "buildHint")
                {
                    _set(build.android ? "Android: Interpreter / AOT / Off (trusted Main.fscript only)"
                                       : build.simple ? "2D: Off / Interpreter / JIT / AOT (trusted Main.fscript only)"
                                                      : "Scene: Interpreter / JIT / AOT (trusted Main.fscript only)");
                }
                else if (_id == "buildOutput")
                {
                    if (project && !project->File().Empty())
                    {
                        const auto _stem = project->File().Stem();
                        _set("out/dist/" + UTF8String(_stem.View()) + "/" + build.Output());
                    }
                    else
                    {
                        _set("Save a project to choose the output folder.");
                    }
                }
                else if (_id == "buildStatus")
                {
                    _set(build.status);
                }
            }
        }

        void Arrange(HWND window, Workspace& view)
        {
            RECT _rect{};
            GetClientRect(window, &_rect);
            RefreshBuild(view.tree);
            view.Arrange({ 0, 0, static_cast<si4>(_rect.right), static_cast<si4>(_rect.bottom) });
            if (window == mainWindow)
            {
                ArrangeProjects(view.tree);
            }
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
                    UTF8String _title;
                    for (auto panel : _panels)
                    {
                        if (!_title.empty())
                        {
                            _title += "  |  ";
                        }
                        _title += definition->Get(definition->elements[workspace->docking.TypeOf(panel).value].text);
                    }
                    const auto _caption = ToWide(_title);
                    SetWindowTextW(item->window, _caption.c_str());
                    item->titles = FlintStd::move(_panels);
                }
            }
        }

        void CloseFloating(Floating& item)
        {
            CancelPreview();
            const auto _window = item.window;
            DestroyWindow(_window);
            FlintStd::erase_if(floating, [=](const auto& entry) { return entry->window == _window; });
        }

        void CloseAll()
        {
            while (!floating.empty())
            {
                CloseFloating(*floating.back());
            }
        }

        bool IsTool(Index panel) const
        {
            if (panel == Index{})
            {
                return false;
            }
            const auto _id = definition->Get(definition->elements[workspace->docking.TypeOf(panel).value].id);
            return _id == "shortcuts" || _id == "layout" || _id == "package" || _id == "build";
        }

        void HideTools()
        {
            for (auto panel : workspace->docking.AllPanels())
            {
                if (IsTool(panel))
                {
                    workspace->docking.Detach(panel);
                }
            }
        }

        RECT FloatingBounds(Index panel, POINT point, Workspace& source, HWND moving = nullptr)
        {
            const auto _bounds = source.docking.ContentBounds(source.tree, panel);
            MONITORINFO _monitor{ sizeof(MONITORINFO) };
            GetMonitorInfoW(MonitorFromPoint(point, MONITOR_DEFAULTTONEAREST), &_monitor);
            const auto& _work = _monitor.rcWork;
            LONG _width = FlintStd::clamp(_bounds.width + 16, 360, 1000);
            LONG _height = FlintStd::clamp(_bounds.height + Docking::FLOATING_HEADER_HEIGHT, 320, 800);
            if (IsTool(panel) && !_bounds.width)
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
            _width = FlintStd::min(_width, _work.right - _work.left);
            _height = FlintStd::min(_height, _work.bottom - _work.top);
            const auto _x = FlintStd::clamp(point.x - 60, _work.left, _work.right - _width);
            const auto _y = FlintStd::clamp(point.y - Docking::FLOATING_HEADER_HEIGHT / 2, _work.top, _work.bottom - _height);
            return { _x, _y, _x + _width, _y + _height };
        }

        HWND ghost = nullptr;
        Caption ghostCaption;
        HWND menuWindow = nullptr;
        Caption menuCaption;
        HWND subWindow = nullptr;
        Caption subCaption;
        TabMenu tabMenu;
        HWND tabOwner = nullptr;
        Index tabTarget{ ~ui4(0) }, clickedTab{ ~ui4(0) };
        POINT tabAnchor{ 0, 0 };
        FlintStd::optional<size> clickedProject;
        FlintEngine::List<Index> tabChoices;
        FlintEngine::List<Index> listedTabs;
        si4 tabPosition = -1;
        si4 tabCount = 0;

        Action windowBranch = Action::None;

        void HideBranch()
        {
            windowBranch = Action::None;
            if (subWindow)
            {
                ShowWindow(subWindow, SW_HIDE);
            }
        }

        void HideMenu()
        {
            HideBranch();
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
            const auto _x = FlintStd::clamp(_popup.left, _work.left, FlintStd::max(_work.left, _work.right - _size.cx));
            const auto _y = FlintStd::clamp(_popup.top, _work.top, FlintStd::max(_work.top, _work.bottom - _size.cy));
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
            Rect _parent{};
            const auto _branch = _menu.Branch(_parent);
            HideBranch();
            if (_branch != Action::None)
            {
                _parent.x += _x - _local.x;
                _parent.y += _y - _local.y;
                OpenWindowBranch(_branch, _parent,
                                 { _work.left, _work.top, _work.right - _work.left, _work.bottom - _work.top });
            }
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
            auto& _caption = window == menuWindow ? menuCaption : window == subWindow ? subCaption : ghostCaption;
            if (message == WM_DESTROY)
            {
                _caption = {};
                if (window == menuWindow)
                {
                    menuWindow = nullptr;
                }
                if (window == subWindow)
                {
                    subWindow = nullptr;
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
            catch (const FlintStd::exception& error)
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
                const auto _title =
                    ToWide(definition->Get(definition->elements[workspace->docking.TypeOf(panel).value].text));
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
                _buffer.Clear();
                _buffer.source = definition;
                const auto _w = static_cast<si4>(bounds.right - bounds.left);
                const auto _h = static_cast<si4>(bounds.bottom - bounds.top);
                const Rect _header{ 1, 1, _w - 2, Docking::FLOATING_HEADER_HEIGHT - 1 };
                const auto& _preview = workspace->tree.StyleOf("dragPreview");
                auto _border = _preview;
                _border.background = _preview.color;
                _buffer.Add({ 0, 0, _w, _h }, _border);
                _buffer.Add({ 1, 1, _w - 2, _h - 2 }, _preview);
                _buffer.Add(_header, workspace->tree.StyleOf("menubar"),
                            definition->elements[workspace->docking.TypeOf(panel).value].text);
            }
            SetWindowPos(ghost, HWND_TOP, bounds.left, bounds.top, bounds.right - bounds.left,
                         bounds.bottom - bounds.top, SWP_NOACTIVATE | SWP_SHOWWINDOW);
        }

        void Detach(Index panel, POINT point, Workspace& source)
        {
            auto _item = FlintStd::make_unique<Floating>(panel, *this);
            const auto _r = FloatingBounds(panel, point, source);
            const auto _window =
                CreateWindowW(L"FlintEditor", L"Flint Editor", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, _r.left, _r.top, _r.right - _r.left,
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
            floating.push_back(FlintStd::move(_item));
            UpdateViews();
            if (IsWindowVisible(mainWindow))
            {
                ShowWindow(_window, SW_SHOW);
            }
        }

        struct Destination
        {
            HWND window = nullptr;
            Docking* dock = nullptr;
        };

        Destination preview;
        POINT dragStart{ 0, 0 };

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
            // NOTE: Vulkan viewports are child windows. Keep floating docks distinct from their owner.
            const auto _hit = GetAncestor(WindowFromPoint(screen), GA_ROOT);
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
            if (_panel == Index{} || (FlintStd::abs(point.x - dragStart.x) < 5 && FlintStd::abs(point.y - dragStart.y) < 5))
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
                CloseFloating(*sourceWindow);
            }
            UpdateViews();
        }

        void MeasureTabs(Workspace& view, const Definition& source)
        {
            if (!tabText)
            {
                tabText = CreateDirectWriteRasterizer();
            }
            for (auto panel : view.docking.AllPanels())
            {
                const auto _title = source.Get(source.elements[panel.value].text);
                view.docking.SetTitleWidth(panel, tabText->Rasterize(_title, 1024).width);
            }
        }

        bool Reload(HWND window)
        {
            try
            {
                auto _def = LoadLayout(DefaultLayout());
                auto _next = FlintStd::make_unique<Workspace>(_def, session, panels);
                MeasureTabs(*_next, *_def);
                _next->onPlayback = [this](PlaybackCommand command)
                {
                    if (onPlayback)
                    {
                        onPlayback(command);
                        return;
                    }
                    playback.Command(command, session);
                    auto& _scene = playback.Current(session);
                    workspace->UseSession(_scene);
                    for (auto& item : floating)
                    {
                        item->view.UseSession(_scene);
                    }
                    if (playback.scene.Active() && !playback.paused)
                    {
                        lastFrame = GetTickCount64();
                        SetTimer(mainWindow, 2, 16, nullptr);
                    }
                    else
                    {
                        KillTimer(mainWindow, 2);
                    }
                    if (command == PlaybackCommand::Play)
                    {
                        ShowPreviewPanel();
                    }
                    UpdateViews();
                };
                if (workspace)
                {
                    workspace->StopPlayback();
                }
                panels->Log(UTF8Text("Editor layouts loaded"));
                CloseAll();
                definition = _def;
                workspace = FlintStd::move(_next);
                LoadProjectView(false);
                shortcutPanel.Refresh(workspace->menu, *definition);
                HideTools();
                UpdateViews();
                return true;
            }
            catch (const FlintStd::exception& error)
            {
                panels->Log(UTF8Text("Layout reload failed"), true);
                MessageBoxA(window, error.what(), "Workspace.fview", MB_ICONERROR);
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
            catch (const FlintStd::exception& error)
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
            if (action == Action::BuildProject)
            {
                if (build.process)
                {
                    return;
                }
                if (project->File().Empty() || project->Dirty())
                {
                    if (MessageBoxW(mainWindow, L"Save the current project before building?", L"Build",
                                    MB_OKCANCEL | MB_ICONQUESTION) != IDOK)
                    {
                        return;
                    }
                    ProjectCommand(Action::SaveProject);
                    if (project->File().Empty() || project->Dirty())
                    {
                        return;
                    }
                }

                const auto _scene = FlintStd::filesystem::absolute(project->File().Native());
                const auto _options = build.Profile() + " -Mode " + build.Mode() + " -GraphicsAPI " + build.Graphics();
                wchar_t _system[MAX_PATH]{};
                GetSystemDirectoryW(_system, MAX_PATH);
                const auto _shell = FlintStd::wstring(_system) + L"\\WindowsPowerShell\\v1.0\\powershell.exe";
                FlintStd::wstring _command = L"powershell.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass "
                                        L"-File tools/BuildProject.ps1 -CMake \"" FLINT_CMAKE L"\" -Scene \"" +
                                        _scene.wstring() + L"\" -PlayerProfile " +
                                        ToWide(_options);
                STARTUPINFOW _startup{ sizeof(STARTUPINFOW) };
                PROCESS_INFORMATION _info{};
                if (!CreateProcessW(_shell.c_str(), _command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW,
                                    nullptr, FLINT_ROOT, &_startup, &_info))
                {
                    throw FlintStd::runtime_error("Could not start the build.");
                }
                CloseHandle(_info.hThread);
                build.process = _info.hProcess;
                const auto _stem = project->File().Stem();
                build.target = UTF8String(_stem.View()) + " / " + build.Profile() + " / " + build.Graphics() + " / " + build.Mode();
                build.status = "Building " + build.target + "...";
                SetTimer(mainWindow, 4, 250, nullptr);
                return;
            }
            if (action == Action::CloseProject)
            {
                project->Close();
                return;
            }
            if (action == Action::SaveProject && !project->File().Empty())
            {
                project->Save(project->File());
                panels->Log(UTF8Text("Saved project"));
                return;
            }

            const bool _open = action == Action::OpenProject;
            const bool _create = action == Action::NewProject;
            FlintStd::wstring _path(32768, L'\0');
            OPENFILENAMEW _dialog{ sizeof(OPENFILENAMEW) };
            _dialog.hwndOwner = mainWindow;
            _dialog.lpstrFile = _path.data();
            _dialog.nMaxFile = static_cast<DWORD>(_path.size());
            _dialog.lpstrTitle = _open ? L"Open Project" : _create ? L"New Project" : L"Save Project As";
            const bool _world = !_create && session.World();
            _dialog.lpstrFilter = _open ? L"Flint (*.flint, *.fworld)\0*.flint;*.fworld\0"
                                      : _world ? L"World (*.fworld)\0*.fworld\0" : L"Flint Project (*.flint)\0*.flint\0";
            _dialog.lpstrDefExt = _world ? L"fworld" : L"flint";
            _dialog.Flags = OFN_EXPLORER | OFN_NOCHANGEDIR | OFN_PATHMUSTEXIST |
                            (_open     ? OFN_FILEMUSTEXIST
                             : _create ? 0
                                       : OFN_OVERWRITEPROMPT);
            if (!(_open ? GetOpenFileNameW(&_dialog) : GetSaveFileNameW(&_dialog)))
            {
                if (CommDlgExtendedError())
                {
                    throw FlintStd::runtime_error("Could not open the project dialog");
                }
                return;
            }
            const auto _file = Path::FromNative(_path.c_str());
            if (_wcsicmp(_file.Native().extension().c_str(), _world ? L".fworld" : L".flint") != 0 &&
                !(_open && _wcsicmp(_file.Native().extension().c_str(), _world ? L".flint" : L".fworld") == 0))
            {
                throw FlintStd::runtime_error("Choose a matching Flint file extension");
            }
            if (_open || _create)
            {
                OpenProjectFile(_file, _create);
            }
            else
            {
                project->Save(_file);
            }
            if (!_open)
            {
                panels->Log(UTF8Text(_create ? "Created project" : "Saved project"));
            }
        }

        void CloseTabMenu()
        {
            const auto _owner = tabOwner;
            tabOwner = nullptr;
            if (subWindow)
            {
                ShowWindow(subWindow, SW_HIDE);
            }
            if (menuWindow)
            {
                ShowWindow(menuWindow, SW_HIDE);
            }
            if (_owner && GetCapture() == _owner)
            {
                ReleaseCapture();
            }
        }

        void DrawTabMenu()
        {
            for (bool child : { false, true })
            {
                if (!child && windowBranch != Action::None)
                {
                    continue;
                }
                auto& _window = child ? subWindow : menuWindow;
                if (child && !tabMenu.Expanded())
                {
                    if (_window)
                    {
                        ShowWindow(_window, SW_HIDE);
                    }
                    break;
                }
                const auto _r = child ? tabMenu.submenu : tabMenu.root;
                if (!_window)
                {
                    _window = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"FlintMenuPopup",
                                              child ? L"Flint Submenu" : L"Flint Menu", WS_POPUP, _r.x, _r.y, _r.width,
                                              _r.height, mainWindow, nullptr, GetModuleHandleW(nullptr), this);
                    if (!_window)
                    {
                        CloseTabMenu();
                        return;
                    }
                }
                auto& _commands = child ? subCaption.commands : menuCaption.commands;
                _commands.source = definition;
                tabMenu.Emit(_commands, workspace->tree, child);
                SetWindowPos(_window, HWND_TOP, _r.x, _r.y, _r.width, _r.height,
                             SWP_NOACTIVATE | (IsWindowVisible(tabOwner ? tabOwner : mainWindow) ? SWP_SHOWWINDOW : 0));
                InvalidateRect(_window, nullptr, FALSE);
            }
        }

        void OpenTabMenu(HWND window, POINT point, FlintEngine::List<UTF8Text> names, bool close, bool fold = false,
                         FlintEngine::List<UTF8Text> list = {})
        {
            ClientToScreen(window, &point);
            MONITORINFO _monitor{ sizeof(MONITORINFO) };
            if (!GetMonitorInfoW(MonitorFromPoint(point, MONITOR_DEFAULTTONEAREST), &_monitor))
            {
                return;
            }
            const auto& _r = _monitor.rcWork;
            tabMenu.Open(workspace->tree, { _r.left, _r.top, _r.right - _r.left, _r.bottom - _r.top }, point.x, point.y,
                         FlintStd::move(names), close, fold, tabPosition, tabCount, FlintStd::move(list));
            tabOwner = window;
            SetCapture(window);
            DrawTabMenu();
        }

        bool DockMenu(HWND window, POINT point, Workspace& view)
        {
            auto& _dock = view.docking;
            tabCount = 0;
            tabPosition = -1;
            listedTabs.clear();
            clickedTab = {};
            tabAnchor = point;
            tabTarget = {};
            if (_dock.HasControl(point.x, point.y) && !_dock.Busy())
            {
                OpenTabMenu(window, point, {}, false, true);
                return true;
            }
            tabTarget = _dock.HeaderAt(point.x, point.y);
            if (tabTarget == Index{} || _dock.Busy())
            {
                return false;
            }
            clickedTab = _dock.TabAt(point.x, point.y);
            listedTabs = _dock.Tabs(tabTarget);
            tabCount = static_cast<si4>(listedTabs.size());
            if (clickedTab != Index{})
            {
                tabPosition =
                    static_cast<si4>(FlintStd::find(listedTabs.begin(), listedTabs.end(), clickedTab) - listedTabs.begin());
            }
            FlintEngine::List<UTF8Text> _list;
            for (auto panel : listedTabs)
            {
                const auto _title = definition->Get(definition->elements[_dock.TypeOf(panel).value].text);
                _list.emplace_back(FlintStd::to_string(_list.size() + 1) + ".  " + UTF8String(_title));
            }
            FlintEngine::List<UTF8Text> _names;
            tabChoices = _dock.AllPanels();
            for (auto panel : tabChoices)
            {
                _names.emplace_back(UTF8String(definition->Get(definition->elements[panel.value].text)));
            }
            OpenTabMenu(window, point, FlintStd::move(_names), clickedTab != Index{}, _dock.CanDisableFold(tabTarget),
                        FlintStd::move(_list));
            return true;
        }

        FlintEngine::List<Index> OpenPanels() const
        {
            auto _open = workspace->docking.Panels();
            for (const auto& item : floating)
            {
                const auto _panels = item->view.docking.Panels();
                _open.insert(_open.end(), _panels.begin(), _panels.end());
            }
            return _open;
        }

        Index AvailablePanel(Index type) const
        {
            const auto _open = OpenPanels();
            auto _panel = type;
            while (FlintStd::find(_open.begin(), _open.end(), _panel) != _open.end())
            {
                _panel = workspace->docking.NextInstance(_panel);
            }
            return _panel;
        }

        void OpenWindowBranch(Action action, Rect parent, Rect work)
        {
            auto& _dock = workspace->docking;
            tabChoices = action == Action::WindowAdd ? _dock.AllPanels() : OpenPanels();
            if (tabChoices.empty())
            {
                return;
            }
            FlintEngine::List<UTF8Text> _labels;
            for (auto panel : tabChoices)
            {
                const auto _type = _dock.TypeOf(panel);
                auto _title = UTF8String(definition->Get(definition->elements[_type.value].text));
                if (_type != panel)
                {
                    _title += " (" + FlintStd::to_string(1 + panel.value / definition->elements.size()) + ")";
                }
                _labels.emplace_back(FlintStd::move(_title));
            }
            windowBranch = action;
            tabMenu.OpenChild(workspace->tree, work, parent, FlintStd::move(_labels));
            DrawTabMenu();
        }

        void AcceptWindowBranch()
        {
            const auto _index = static_cast<size>(tabMenu.Choice() - 2);
            if (_index >= tabChoices.size())
            {
                return;
            }
            const auto _panel = tabChoices[_index];
            if (windowBranch == Action::WindowList)
            {
                Dispatch({ Action::ShowPanel, _panel });
                return;
            }
            const auto _add = windowBranch == Action::WindowAdd;
            HideMenu();
            auto& _dock = workspace->docking;
            if (_add)
            {
                const auto _instance = AvailablePanel(_panel);
                if (_instance == _panel && IsTool(_panel))
                {
                    Dispatch({ Action::ShowPanel, _panel });
                    return;
                }
                _dock.Restore(_instance);
                _dock.Select(_instance);
            }
            else if (!_dock.Detach(_panel))
            {
                for (const auto& item : floating)
                {
                    if (item->view.docking.Detach(_panel))
                    {
                        if (item->view.docking.Panels().empty())
                        {
                            CloseFloating(*item);
                        }
                        break;
                    }
                }
            }
            UpdateViews();
        }

        void AcceptTabMenu(Workspace& view, Floating* owner)
        {
            const auto _choice = tabMenu.Choice();
            if (!_choice)
            {
                tabMenu.Navigate(1, 0);
                DrawTabMenu();
                return;
            }
            CloseTabMenu();
            if (tabMenu.Listing() && _choice >= 2 && static_cast<size>(_choice - 2) < listedTabs.size())
            {
                view.docking.Select(listedTabs[_choice - 2]);
                UpdateViews();
                return;
            }
            if (_choice == TabMenu::DISABLE_FOLD)
            {
                view.docking.DisableFold(tabTarget, tabAnchor.x, tabAnchor.y);
                UpdateViews();
                return;
            }
            if (tabTarget == Index{})
            {
                if (_choice == 1)
                {
                    Dispatch({ Action::CloseProject }, clickedProject);
                }
                else
                {
                    Dispatch({ _choice == 2 ? Action::NewProject : Action::OpenProject });
                }
                return;
            }
            auto& _dock = view.docking;
            if (_choice == 1 && clickedTab != Index{})
            {
                if (_dock.Detach(clickedTab) && owner && _dock.Panels().empty())
                {
                    CloseFloating(*owner);
                }
            }
            else if (_choice < 0)
            {
                const auto _position = _choice == TabMenu::MOVE_FIRST ? 0
                                       : _choice == TabMenu::MOVE_LAST
                                           ? tabCount - 1
                                           : tabPosition + (_choice == TabMenu::MOVE_LEFT ? -1 : 1);
                _dock.MoveTab(clickedTab, _position);
            }
            else if (_choice >= 2 && static_cast<size>(_choice - 2) < tabChoices.size())
            {
                _dock.AddTab(tabTarget, AvailablePanel(tabChoices[_choice - 2]));
            }
            UpdateViews();
        }

        void Dispatch(Command command, FlintStd::optional<size> tab = {})
        {
            HideMenu();
            if (command.action == Action::NewProject || command.action == Action::OpenProject ||
                command.action == Action::SaveProject || command.action == Action::SaveAs ||
                command.action == Action::BuildProject || command.action == Action::CloseProject)
            {
                try
                {
                    const auto _previous = project ? project->File() : Path{};
                    if (tab)
                    {
                        if (command.action == Action::CloseProject)
                        {
                            project->Close(*tab);
                        }
                        else
                        {
                            project->Select(*tab);
                        }
                    }
                    else
                    {
                        ProjectCommand(command.action);
                    }
                    if (project && _previous != project->File())
                    {
                        workspace->StopPlayback();
                        LoadProjectView(true);
                        try
                        {
                            shortcuts.SetProject(ProjectFile());
                        }
                        catch (const FlintStd::exception& error)
                        {
                            MessageBoxA(mainWindow, error.what(), "Could not load project shortcuts", MB_ICONWARNING);
                        }
                        shortcutPanel.Refresh(workspace->menu, *definition);
                    }
                }
                catch (const FlintStd::exception& error)
                {
                    panels->Log(UTF8Text("Project operation failed"), true);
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
                if (command.action == Action::ShowPanel && IsTool(command.panel) &&
                    !workspace->docking.Select(command.panel))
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
                    HideTools();
                }
                SetTimer(mainWindow, 1, 600, nullptr);
            }
            UpdateViews();
        }

        si4 CaptionHeight(HWND window)
        {
            return window == mainWindow && workspace ? workspace->menu.HeaderHeight(workspace->tree)
                                                     : Docking::FLOATING_HEADER_HEIGHT;
        }

        CaptionButton ButtonAt(HWND window, POINT point)
        {
            RECT _client{};
            GetClientRect(window, &_client);
            if (!PtInRect(&_client, point) || point.y >= CaptionHeight(window))
            {
                return CaptionButton::None;
            }
            const auto _slot = (_client.right - 1 - point.x) / CAPTION_BUTTON_WIDTH;
            return _slot < 3 ? static_cast<CaptionButton>(3 - _slot) : CaptionButton::None;
        }

        LRESULT FrameHit(HWND window, POINT point, Workspace* view, bool floatingWindow)
        {
            ScreenToClient(window, &point);
            RECT _client{};
            GetClientRect(window, &_client);
            if (!IsZoomed(window))
            {
                constexpr LONG EDGE_SIZE = 5;
                const bool _left = point.x < EDGE_SIZE;
                const bool _right = point.x >= _client.right - EDGE_SIZE;
                if (point.y < EDGE_SIZE)
                {
                    return _left ? HTTOPLEFT : _right ? HTTOPRIGHT : HTTOP;
                }
                if (point.y >= _client.bottom - EDGE_SIZE)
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
                if (view && (floatingWindow ? view->docking.TabAt(point.x, point.y) != Index{} ||
                                                  view->docking.ScrollButtonAt(point.x, point.y) ||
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
            auto& _commands = item.commands.rectangles;
            const auto _stroke = [&](si4 x, si4 y, si4 width, si4 height)
            { _commands.emplace_back(DrawRectangle{ { x, y, width, height }, _icon }); };
            for (auto button : { CaptionButton::Minimize, CaptionButton::Maximize, CaptionButton::Close })
            {
                const auto _left =
                    static_cast<si4>(_client.right - (4 - static_cast<LONG>(button)) * CAPTION_BUTTON_WIDTH);
                if (button == item.hover)
                {
                    item.commands.Add({ _left, 0, CAPTION_BUTTON_WIDTH, CaptionHeight(window) },
                                      button == CaptionButton::Close ? workspace->tree.StyleOf("captionClose")
                                                                     : _caption);
                }
                const si4 _x = _left + CAPTION_BUTTON_WIDTH / 2;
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

        static void CopyTerminal(HWND window, const Terminal& terminal)
        {
            UTF8String _text;
            for (size i = 0; i < terminal.Count(); ++i)
            {
                const auto _line = terminal.Line(i, false);
                _text.append(_line.View()).append("\r\n");
            }
            const auto _wide = ToWide(_text);
            const auto _bytes = (_wide.size() + 1) * sizeof(wchar_t);
            if (!OpenClipboard(window))
            {
                return;
            }
            auto _block = GlobalAlloc(GMEM_MOVEABLE, _bytes);
            if (auto* _data = GlobalLock(_block))
            {
                FlintStd::memcpy(_data, _wide.c_str(), _bytes);
                GlobalUnlock(_block);
                if (EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, _block))
                {
                    _block = nullptr;
                }
            }
            if (_block)
            {
                GlobalFree(_block);
            }
            CloseClipboard();
        }

        LRESULT HandleWindow(HWND window, UINT message, WPARAM key, LPARAM data)
        {
            auto* _float = reinterpret_cast<Floating*>(GetWindowLongPtrW(window, 0));
            auto* _view = _float ? &_float->view : workspace.get();
            auto& _caption = _float ? _float->caption : mainCaption;
            if (packages.removal.owner == window)
            {
                if (message == WM_KILLFOCUS || message == WM_CANCELMODE || message == WM_CLOSE ||
                    message == WM_DESTROY || message == WM_NCLBUTTONDOWN)
                {
                    packages.removal = {};
                    InvalidateRect(window, nullptr, FALSE);
                }
                else if ((message >= WM_MOUSEFIRST && message <= WM_MOUSELAST) ||
                         (message >= WM_KEYFIRST && message <= WM_KEYLAST && message != WM_SYSKEYDOWN) ||
                         message == WM_CONTEXTMENU)
                {
                    packages.Sync(ProjectFile());
                    packages.removal.Handle(packages.store, _view->tree.BoundsOf("pkgRows"), message, key,
                                            GET_X_LPARAM(data), GET_Y_LPARAM(data), packages.status);
                    InvalidateRect(window, nullptr, FALSE);
                    return 0;
                }
            }
            const auto _scrollRows = [this](Workspace& view, si4 x, si4 y, si4 delta)
            {
                auto& _content = view.ContentAt(x, y);
                return packages.Scroll(_content.tree, x, y, delta) ||
                       _content.panels->Scroll(_content.tree, x, y, delta, playback.Current(session)) ||
                       shortcutPanel.Scroll(_content.tree, x, y, delta) || _content.history.Scroll(x, y, delta);
            };
            if (message == WM_LBUTTONDOWN || message == WM_RBUTTONDOWN || message == WM_KILLFOCUS ||
                message == WM_NCLBUTTONDOWN || message == WM_CANCELMODE)
            {
                _caption.terminal.reset();
                packages.typing = nullptr;
                _caption.highSurrogate = 0;
            }
            if (message == WM_KEYDOWN || message == WM_CHAR)
            {
                if (packages.Input(window, message, key))
                {
                    InvalidateRect(window, nullptr, FALSE);
                    return 0;
                }
                if (auto _shell = _caption.terminal.lock(); _shell && _shell->Running() &&
                    _shell == panels->Shells().Current())
                {
                    if (message == WM_KEYDOWN)
                    {
                        switch (key)
                        {
                        case VK_UP:
                            _shell->Send("\x1b[A");
                            break;
                        case VK_DOWN:
                            _shell->Send("\x1b[B");
                            break;
                        case VK_RIGHT:
                            _shell->Send("\x1b[C");
                            break;
                        case VK_LEFT:
                            _shell->Send("\x1b[D");
                            break;
                        case VK_HOME:
                            _shell->Send("\x1b[H");
                            break;
                        case VK_END:
                            _shell->Send("\x1b[F");
                            break;
                        case VK_DELETE:
                            _shell->Send("\x1b[3~");
                            break;
                        }
                    }
                    else if (key == 22)
                    {
                        if (OpenClipboard(window))
                        {
                            const auto _handle = GetClipboardData(CF_UNICODETEXT);
                            if (const auto* _text = static_cast<const wchar_t*>(GlobalLock(_handle)))
                            {
                                // NOTE: Paste one line without submitting it.
                                const auto _length = static_cast<si4>(FlintStd::min<size>(wcscspn(_text, L"\r\n"), 16000));
                                UTF8String _bytes(_length * 4, '\0');
                                const auto _count = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, _text, _length,
                                                                        _bytes.Bytes(), _length * 4, nullptr, nullptr);
                                _shell->Send(UTF8StringView(_bytes.Bytes(), _count));
                                GlobalUnlock(_handle);
                            }
                            CloseClipboard();
                        }
                    }
                    else if (IS_HIGH_SURROGATE(key))
                    {
                        _caption.highSurrogate = static_cast<wchar_t>(key);
                    }
                    else
                    {
                        const wchar_t _units[]{ _caption.highSurrogate, static_cast<wchar_t>(key) };
                        const bool _pair = _caption.highSurrogate && IS_LOW_SURROGATE(key);
                        _caption.highSurrogate = 0;
                        char _bytes[4]{};
                        const auto _count = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, _units + (_pair ? 0 : 1),
                                                                _pair ? 2 : 1, _bytes, 4, nullptr, nullptr);
                        _shell->Send(UTF8StringView(_bytes, _count));
                    }
                    return 0;
                }
            }
            const POINT _point{ GET_X_LPARAM(data), GET_Y_LPARAM(data) };
            if (windowBranch != Action::None && window == mainWindow)
            {
                if (message == WM_MOUSEMOVE || message == WM_LBUTTONDOWN)
                {
                    auto _screen = _point;
                    ClientToScreen(window, &_screen);
                    const auto _bounds = tabMenu.submenu;
                    if (_screen.x >= _bounds.x && _screen.x < _bounds.x + _bounds.width && _screen.y >= _bounds.y &&
                        _screen.y < _bounds.y + _bounds.height)
                    {
                        tabMenu.Move(_screen.x, _screen.y);
                        if (message == WM_LBUTTONDOWN)
                        {
                            AcceptWindowBranch();
                        }
                        else
                        {
                            DrawTabMenu();
                        }
                        return 0;
                    }
                    if (tabMenu.Choice())
                    {
                        tabMenu.Navigate(-1, 0);
                        DrawTabMenu();
                    }
                }
                if (message == WM_MOUSEWHEEL)
                {
                    tabMenu.Scroll(GET_WHEEL_DELTA_WPARAM(key) > 0 ? -3 : 3);
                    tabMenu.Move(_point.x, _point.y);
                    DrawTabMenu();
                    return 0;
                }
                if (message == WM_KEYDOWN)
                {
                    if (key == VK_RETURN && tabMenu.Choice())
                    {
                        AcceptWindowBranch();
                        return 0;
                    }
                    if (key == VK_RIGHT || key == VK_RETURN ||
                        (tabMenu.Choice() && (key == VK_LEFT || key == VK_UP || key == VK_DOWN)))
                    {
                        tabMenu.Navigate((key == VK_RIGHT || key == VK_RETURN) - (key == VK_LEFT),
                                         (key == VK_DOWN) - (key == VK_UP));
                        DrawTabMenu();
                        return 0;
                    }
                }
            }
            if (tabOwner && window == tabOwner)
            {
                if (message == WM_CANCELMODE || message == WM_KILLFOCUS || message == WM_CAPTURECHANGED ||
                    message == WM_MOVE || message == WM_SIZE || message == WM_CLOSE || message == WM_RBUTTONDOWN)
                {
                    CloseTabMenu();
                }
                else if (message == WM_MOUSEMOVE || message == WM_LBUTTONDOWN)
                {
                    auto _screen = _point;
                    ClientToScreen(window, &_screen);
                    const bool _inside = tabMenu.Move(_screen.x, _screen.y);
                    if (message == WM_MOUSEMOVE)
                    {
                        DrawTabMenu();
                    }
                    else if (_inside)
                    {
                        AcceptTabMenu(*_view, _float);
                    }
                    else
                    {
                        CloseTabMenu();
                    }
                    return 0;
                }
                else if (message == WM_MOUSEWHEEL && tabMenu.Expanded())
                {
                    tabMenu.Scroll(GET_WHEEL_DELTA_WPARAM(key) > 0 ? -3 : 3);
                    tabMenu.Move(_point.x, _point.y);
                    DrawTabMenu();
                    return 0;
                }
                else if (message == WM_MOUSEWHEEL || message == WM_LBUTTONDBLCLK || message == WM_SYSKEYDOWN)
                {
                    CloseTabMenu();
                    return 0;
                }
                else if (message == WM_KEYDOWN)
                {
                    if (key == VK_ESCAPE)
                    {
                        CloseTabMenu();
                    }
                    else if (key == VK_RETURN)
                    {
                        AcceptTabMenu(*_view, _float);
                    }
                    else
                    {
                        tabMenu.Navigate((key == VK_RIGHT) - (key == VK_LEFT), (key == VK_DOWN) - (key == VK_UP));
                        DrawTabMenu();
                    }
                    return 0;
                }
            }
            switch (message)
            {
            case ARRANGE_AFTER_PRESS:
                if (_view)
                {
                    Arrange(window, *_view);
                }
                return 0;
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
            case WM_NCRBUTTONUP:
                if (_float && key == HTCAPTION)
                {
                    auto _client = _point;
                    ScreenToClient(window, &_client);
                    if (DockMenu(window, _client, *_view))
                    {
                        return 0;
                    }
                }
                break;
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
                if (_view && _view->EditView().Editing() && message != WM_CAPTURECHANGED)
                {
                    _caption.highSurrogate = 0;
                    _view->EditView().EndEdit(false);
                    InvalidateRect(window, nullptr, FALSE);
                }
                if (workspace)
                {
                    shortcutPanel.Cancel();
                    _caption.scrollDrag.reset();
                    _caption.pressed = CaptionButton::None;
                    _view->playbackHover = _view->playbackPressed = {};
                    CancelPreview();
                    _view->docking.End(true);
                    if (message == WM_KILLFOCUS)
                    {
                        _view->docking.DismissOutside(-1, -1);
                    }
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
                    if (_view->docking.HasControl(_cursor.x, _cursor.y) ||
                        _view->docking.ScrollButtonAt(_cursor.x, _cursor.y))
                    {
                        SetCursor(LoadCursorW(nullptr, IDC_HAND));
                        return TRUE;
                    }
                    if (const auto _axis = _view->docking.HorizontalDivider(_cursor.x, _cursor.y))
                    {
                        SetCursor(LoadCursorW(nullptr, *_axis ? IDC_SIZEWE : IDC_SIZENS));
                        return TRUE;
                    }
                }
                break;
            case WM_CHAR:
                if (_view && _view->EditView().Editing())
                {
                    if (key == VK_BACK)
                    {
                        _view->EditView().Backspace();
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
                            _view->EditView().Input(UTF8Text(UTF8String(_bytes, _count)));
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
                if (_view->EditView().Editing())
                {
                    if (key == VK_UP || key == VK_DOWN)
                    {
                        _view->EditView().RecallCommand(key == VK_UP);
                        InvalidateRect(window, nullptr, FALSE);
                    }
                    else if (key == VK_ESCAPE || key == VK_RETURN)
                    {
                        _caption.highSurrogate = 0;
                        if (key == VK_RETURN)
                        {
                            _view->EditView().SubmitCommand();
                        }
                        else
                        {
                            _view->EditView().EndEdit(false);
                        }
                        SetTimer(mainWindow, 1, 600, nullptr);
                        UpdateViews();
                    }
                    return _handled;
                }
                if (shortcutPanel.Recording() && _view->Showing(shortcutPanel.Panel()))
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
                    if (_caption.scrollDrag)
                    {
                        return 0;
                    }
                    const auto _pixels = _delta > 0 ? -FlintStd::max(1, _delta / 2) : FlintStd::max(1, -_delta / 2);
                    if (_view->docking.ScrollTabs(_cursor.x, _cursor.y, _pixels))
                    {
                        Arrange(window, *_view);
                        return 0;
                    }
                    if (_scrollRows(*_view, _cursor.x, _cursor.y, _delta > 0 ? -3 : 3))
                    {
                        InvalidateRect(window, nullptr, FALSE);
                        return 0;
                    }
                }
                break;
            case WM_MOUSELEAVE:
                if (_view)
                {
                    _view->playbackHover = {};
                }
                _caption.hover = CaptionButton::None;
                InvalidateRect(window, nullptr, FALSE);
                return 0;
            case WM_MOUSEMOVE:
                if (_view && _caption.scrollDrag)
                {
                    auto& _bar = *_caption.scrollDrag;
                    const auto _row = _bar.Row(_point.y - _caption.grabOffset);
                    if (_row != _bar.first)
                    {
                        _scrollRows(*_view, _bar.track.x, _bar.track.y, _row - _bar.first);
                        _bar.first = _row;
                        InvalidateRect(window, nullptr, FALSE);
                    }
                    return 0;
                }
                if (_view && !_view->docking.Busy())
                {
                    const auto _hover = ButtonAt(window, _point);
                    const auto _playback =
                        !_float && !workspace->menu.Open() ? _view->PlaybackAt(_point.x, _point.y) : ElementHandle{};
                    if (_hover != _caption.hover || _playback != _view->playbackHover)
                    {
                        _view->playbackHover = _playback;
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
                if (_caption.scrollDrag)
                {
                    _caption.scrollDrag.reset();
                    ReleaseCapture();
                    return 0;
                }
                if (_view && _view->playbackPressed != ElementHandle{})
                {
                    const auto _pressed = _view->playbackPressed;
                    const auto _hit = _view->PlaybackAt(_point.x, _point.y);
                    _view->playbackPressed = {};
                    ReleaseCapture();
                    if (_pressed == _hit)
                    {
                        _view->Activate(_pressed);
                    }
                    _view->playbackHover = _view->PlaybackAt(_point.x, _point.y);
                    InvalidateRect(window, nullptr, FALSE);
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
                if (_view && !_view->menu.Open() && !_view->docking.HasControl(_point.x, _point.y) &&
                    _view->docking.Begin(_point.x, _point.y))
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
                                CloseFloating(*_float);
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
                SetFocus(window);
                if (!workspace || workspace->docking.Busy())
                {
                    return 0;
                }
                if (shortcutPanel.Recording())
                {
                    shortcutPanel.Cancel();
                    InvalidateRect(window, nullptr, FALSE);
                }
                if (_view->EditView().Editing())
                {
                    _view->EditView().EndEdit(true);
                    _caption.highSurrogate = 0;
                    SetTimer(mainWindow, 1, 600, nullptr);
                    UpdateViews();
                }
                const auto _x = GET_X_LPARAM(data);
                const auto _y = GET_Y_LPARAM(data);
                if (!workspace->menu.Open() && !_view->docking.HasControl(_x, _y) &&
                    _view->docking.DismissOutside(_x, _y))
                {
                    // NOTE: Hit-test this press before closing the temporary pane shifts the target.
                    PostMessageW(window, ARRANGE_AFTER_PRESS, 0, 0);
                }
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
                    if (!_float)
                    {
                        if (const auto _button = _view->PlaybackAt(_x, _y); _button != ElementHandle{})
                        {
                            _view->playbackPressed = _view->playbackHover = _button;
                            SetCapture(window);
                            InvalidateRect(window, nullptr, FALSE);
                            return 0;
                        }
                        for (size i = 0; i < projectTabs.size(); ++i)
                        {
                            const auto& _r = projectTabs[i].bounds;
                            if (_x >= _r.x && _x < _r.x + _r.width && _y >= _r.y && _y < _r.y + _r.height)
                            {
                                Dispatch({ Action::OpenProject }, i);
                                return 0;
                            }
                        }
                    }
                    if (_view->docking.ScrollTabs(_x, _y) || _view->docking.ExpandAt(_x, _y))
                    {
                        Arrange(window, *_view);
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
                if (message == WM_RBUTTONDOWN)
                {
                    if (DockMenu(window, _point, *_view))
                    {
                        return 0;
                    }
                    const auto _area = _view->tree.BoundsOf("projectTabs");
                    if (!_float && project && _x >= _area.x && _x < _area.x + _area.width && _y >= _area.y &&
                        _y < _area.y + _area.height)
                    {
                        FlintStd::optional<size> _tab;
                        for (size i = 0; i < projectTabs.size(); ++i)
                        {
                            const auto& _r = projectTabs[i].bounds;
                            if (_x >= _r.x && _x < _r.x + _r.width)
                            {
                                _tab = i;
                                break;
                            }
                        }
                        clickedProject = _tab;
                        OpenTabMenu(window, _point, { UTF8Text("New Project..."), UTF8Text("Open Project...") },
                                    _tab && (project->Count() > 1 || !project->File().Empty()));
                        return 0;
                    }
                }
                auto& _content = _view->ContentAt(_x, _y);
                for (const auto& bar : _content.scrollBars)
                {
                    if (bar.Contains(_x, _y))
                    {
                        if (message == WM_LBUTTONDOWN)
                        {
                            const auto _offset = _y - bar.thumb.y;
                            const bool _inside = _offset >= 0 && _offset < bar.thumb.height;
                            _caption.scrollDrag = bar;
                            _caption.grabOffset = _inside ? _offset : bar.thumb.height / 2;
                            SetCapture(window);
                            if (!_inside)
                            {
                                SendMessageW(window, WM_MOUSEMOVE, MK_LBUTTON, data);
                            }
                        }
                        return 0;
                    }
                }
                if (shortcutPanel.Press(_content.tree, _x, _y, message == WM_RBUTTONDOWN))
                {
                    InvalidateRect(window, nullptr, FALSE);
                    return 0;
                }
                const auto _output = _content.tree.BoundsOf("shellOutput");
                if (message == WM_LBUTTONDOWN && _x >= _output.x && _y >= _output.y &&
                    _x < _output.x + _output.width && _y < _output.y + _output.height)
                {
                    _caption.terminal = panels->Shells().Current();
                    return 0;
                }
                const auto _hit = _content.tree.HitTest(GET_X_LPARAM(data), GET_Y_LPARAM(data));
                auto* _state = _content.tree.Resolve(_hit);
                if (!_state || !_state->style.enabled)
                {
                    return 0;
                }
                const auto _control = definition->Get(definition->elements[_hit.index.value].id);
                if (message == WM_LBUTTONDOWN && _control.starts_with("pkg"))
                {
                    packages.Sync(ProjectFile());
                    packages.Press(window, _control, _x, _y);
                    UpdateViews();
                    return 0;
                }
                if (message == WM_LBUTTONDOWN && !build.process && build.Change(_control))
                {
                    UpdateViews();
                    return 0;
                }
                if (message == WM_LBUTTONDOWN && _control == "buildStart")
                {
                    Dispatch({ Action::BuildProject });
                    return 0;
                }
                if (message != WM_LBUTTONDOWN ||
                    (!_content.panels->Press(_content.tree, _x, _y, playback.Current(session)) &&
                     !_content.history.Seek(_x, _y, playback.Current(session)) &&
                     !((key & MK_SHIFT) && _content.BeginEdit(_hit))))
                {
                    const auto _id = definition->Get(definition->elements[_hit.index.value].id);
                    const auto _previous = panels->Shells().Current();
                    if (_id == "shellCopy" && message == WM_LBUTTONDOWN && _previous)
                    {
                        CopyTerminal(window, *_previous);
                        return 0;
                    }
                    _content.Activate(_hit, message == WM_RBUTTONDOWN);
                    if (_id == "shellNew" && _previous == panels->Shells().Current())
                    {
                        UpdateViews();
                        return 0;
                    }
                    if (message == WM_LBUTTONDOWN && (_id == "shellNew" || _id == "shellNext" || _id == "shellStop"))
                    {
                        _caption.terminal = panels->Shells().Current();
                        SetTimer(mainWindow, 3, 33, nullptr);
                    }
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
                        if (_view->tree.BoundsOf("pkgRows").height > 0)
                        {
                            packages.Sync(ProjectFile());
                            packages.Emit(_caption.commands, _view->tree);
                            if (packages.removal.owner == window)
                            {
                                packages.removal.Emit(_caption.commands, _view->tree.BoundsOf("pkgRows"));
                            }
                        }
                        if (!_float)
                        {
                            EmitProjects(_caption.commands, _view->tree);
                        }
                        EmitCaption(window, _caption);
                        _retry = !_caption.renderer->Draw(_caption.commands);
                        SyncViewports(window, *_view, _caption);
                    }
                }
                catch (const FlintStd::exception& error)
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
                if (window == mainWindow && key == 5 && packages.Poll(window))
                {
                    UpdateViews();
                    return 0;
                }
                if (window == mainWindow && key == 4 && build.process)
                {
                    if (WaitForSingleObject(build.process, 0) == WAIT_OBJECT_0)
                    {
                        DWORD _code = 1;
                        GetExitCodeProcess(build.process, &_code);
                        CloseHandle(build.process);
                        build.process = nullptr;
                        KillTimer(mainWindow, 4);
                        build.status = build.target + (_code == 0 ? " succeeded." : " failed. Check build.log.");
                        UpdateViews();
                    }
                    return 0;
                }
                if (window == mainWindow && key == 3)
                {
                    if (!panels->Shells().Current())
                    {
                        KillTimer(mainWindow, 3);
                    }
                    else if (panels->Shells().Poll())
                    {
                        if (!panels->Shells().Current()->Running())
                        {
                            UpdateViews();
                        }
                        InvalidateRect(mainWindow, nullptr, FALSE);
                        for (auto& item : floating)
                        {
                            InvalidateRect(item->window, nullptr, FALSE);
                        }
                    }
                    return 0;
                }
                if (window == mainWindow && key == 2 && playback.scene.Active() && !playback.paused)
                {
                    const auto _now = GetTickCount64();
                    const float _seconds = FlintStd::min(0.1f, float(_now - lastFrame) * 0.001f);
                    lastFrame = _now;
                    if (!IsIconic(mainWindow))
                    {
                        // NOTE: Advance once, then present the same instant in every dock and floating view.
                        playback.Advance(_seconds);
                        const auto _draw = [_seconds](Caption& caption)
                        {
                            for (auto& entry : caption.viewports)
                            {
                                if (entry.second)
                                {
                                    entry.second->Tick(_seconds);
                                }
                            }
                        };
                        _draw(mainCaption);
                        for (auto& item : floating)
                        {
                            _draw(item->caption);
                        }
                    }
                    return 0;
                }
                if (window == mainWindow && key == 1)
                {
                    Checkpoint();
                    return 0;
                }
                break;
            case WM_CLOSE:
                if (_float)
                {
                    CloseFloating(*_float);
                    return 0;
                }
                if (!Checkpoint())
                {
                    return 0;
                }
                workspace->StopPlayback();
                CloseAll();
                break;
            case WM_DESTROY:
                _caption.viewports.clear();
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

        void OpenProjectFile(const Path& path, bool create = false)
        {
            const auto _world = create ? files.CreateProject(path) : IO::StartupWorld(path);
            project->Open(_world);
            if (_world != path)
            {
                manifests[path.Native().parent_path()] = path;
            }
        }

        Path ProjectFile() const
        {
            if (!project || project->File().Empty())
            {
                return {};
            }
            const auto& _file = project->File();
            if (_file.Native().extension() == L".fworld")
            {
                for (auto _dir = _file.Native().parent_path(); !_dir.empty() && _dir != _dir.root_path();
                     _dir = _dir.parent_path())
                {
                    const auto _found = manifests.find(_dir);
                    if (_found != manifests.end())
                    {
                        return _found->second;
                    }
                }
            }
            return _file;
        }

        bool InitializeProjects(const wchar_t* path)
        {
            try
            {
                project = FlintStd::make_unique<ProjectSession>(session, files,
                                                           FlintEngine::IO::ProjectFiles::RecoveryDirectory());
                if (path)
                {
                    OpenProjectFile(Path::FromNative(FlintStd::filesystem::absolute(path)));
                }
                return true;
            }
            catch (const FlintStd::exception& error)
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
                const auto _settings = FlintEngine::IO::ExecutableDirectory().Join(UTF8Text("Settings"));
                shortcuts.Initialize(PersonalShortcutPath(_settings), _settings.Join(UTF8Text("Shortcuts.cfg")));
                if (project && !project->File().Empty())
                {
                    shortcuts.SetProject(ProjectFile());
                }
            }
            catch (const FlintStd::exception& error)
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

            const auto _window = CreateWindowW(_type.lpszClassName, L"Flint Editor", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CW_USEDEFAULT,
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
        : m_impl(FlintStd::make_unique<Impl>())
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

    void EditorHost::SetPlaybackHandler(FlintStd::function<void(PlaybackCommand)> handler)
    {
        m_impl->onPlayback = FlintStd::move(handler);
    }

    bool EditorHost::InitializeProjects(const wchar_t* path)
    {
        return m_impl->InitializeProjects(path);
    }

    HWND EditorHost::CreateWindowHandle(HINSTANCE instance)
    {
        return m_impl->CreateWindowHandle(instance);
    }
}
