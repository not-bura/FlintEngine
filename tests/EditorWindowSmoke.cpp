#include "Domain/Std/Containers.h"
#include "Domain/Std/Text.h"

#include "EditorHost.h"
#include "Docking.h"
#include "Win32Renderer.h"
#include "Win32Shortcuts.h"
#include <dwmapi.h>
#include <string_view>
#include <vector>

namespace
{
    LRESULT Hit(HWND window, LONG x, LONG y)
    {
        POINT _point{ x, y };
        ClientToScreen(window, &_point);
        return SendMessageW(window, WM_NCHITTEST, 0, MAKELPARAM(_point.x, _point.y));
    }

    void Drag(HWND from, LPARAM start, HWND to, POINT target)
    {
        ClientToScreen(to, &target);
        ScreenToClient(from, &target);
        SendMessageW(from, WM_LBUTTONDOWN, MK_LBUTTON, start);
        SendMessageW(from, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(target.x, target.y));
        SendMessageW(from, WM_LBUTTONUP, 0, MAKELPARAM(target.x, target.y));
    }

    HWND OwnedPanel(HWND owner, FlintStd::wstring_view title, HWND exclude = nullptr)
    {
        const auto _thread = GetCurrentThreadId();
        for (auto window = GetTopWindow(nullptr); window; window = GetWindow(window, GW_HWNDNEXT))
        {
            if (window == exclude || GetWindowThreadProcessId(window, nullptr) != _thread ||
                GetWindow(window, GW_OWNER) != owner)
            {
                continue;
            }
            wchar_t _text[128]{};
            GetWindowTextW(window, _text, 128);
            if (title == _text)
            {
                return window;
            }
        }
        return nullptr;
    }
}

int main()
{
    using FlintEngine::Editor::Docking;
    const auto _text = FlintEngine::Editor::CreateDirectWriteRasterizer();
    const auto _width = [&](FlintEngine::UTF8StringView title)
    { return _text->Rasterize(title, 1024).width + Docking::TAB_PADDING; };
    const auto _hierarchyWidth = _width("Hierarchy");
    const auto _sceneWidth = _width("Scene");
    const auto _secondTab = Docking::FLOATING_INSET + _hierarchyWidth + 15;
    FlintEngine::Editor::EditorHost _editor;
    const auto _main = _editor.CreateWindowHandle(GetModuleHandleW(nullptr));
    if (!_main)
    {
        return 1;
    }

    {
        FlintEngine::Editor::EditorHost _other;
        const auto _secondWindow = _other.CreateWindowHandle(GetModuleHandleW(nullptr));
        if (!_secondWindow || _secondWindow == _main || _editor.CreateWindowHandle(GetModuleHandleW(nullptr)) != _main)
        {
            return 30;
        }
        SendMessageW(_secondWindow, WM_CLOSE, 0, 0);
        MSG _message{};
        if (!IsWindow(_main) || IsWindow(_secondWindow) ||
            PeekMessageW(&_message, nullptr, WM_QUIT, WM_QUIT, PM_NOREMOVE))
        {
            return 31;
        }
    }

    MONITORINFO _monitor{ sizeof(MONITORINFO) };
    GetMonitorInfoW(MonitorFromWindow(_main, MONITOR_DEFAULTTONEAREST), &_monitor);
    const auto& _work = _monitor.rcWork;
    SetWindowPos(_main, nullptr, _work.right - 180, _work.bottom - 80, 640, 360, SWP_NOZORDER | SWP_NOACTIVATE);
    SendMessageW(_main, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(20, 12));
    const auto _popup = OwnedPanel(_main, L"Flint Menu");
    RECT _menu{}, _parent{};
    GetWindowRect(_main, &_parent);
    if (!_popup || GetCapture() != _main || !GetWindowRect(_popup, &_menu) || _menu.left < _work.left ||
        _menu.right > _work.right || _menu.top < _work.top || _menu.bottom > _work.bottom || _menu.top >= _parent.top)
    {
        return 32;
    }
    SendMessageW(_main, WM_MOUSEMOVE, 0, MAKELPARAM(56, 12));
    RECT _edit{};
    if (!GetWindowRect(_popup, &_edit) || _edit.bottom - _edit.top >= _menu.bottom - _menu.top)
    {
        return 33;
    }
    POINT _undo{ _edit.left + 15, _edit.top + 8 };
    ScreenToClient(_main, &_undo);
    SendMessageW(_main, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(_undo.x, _undo.y));
    if (GetCapture() != _main)
    {
        return 37;
    }
    POINT _settings{ _edit.left + 15, _edit.bottom - 8 };
    ScreenToClient(_main, &_settings);
    SendMessageW(_main, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(_settings.x, _settings.y));
    const auto _shortcuts = OwnedPanel(_main, L"Shortcuts");
    if (GetCapture() == _main || !_shortcuts)
    {
        return 34;
    }
    using FlintEngine::Editor::ShortcutKey;
    if (ShortcutKey(VK_XBUTTON1, false, false, false) != "MouseBack" ||
        ShortcutKey(VK_XBUTTON2, false, false, false) != "MouseForward" ||
        SendMessageW(_main, WM_XBUTTONDOWN, MAKEWPARAM(0, XBUTTON1), 0) != TRUE ||
        SendMessageW(_main, WM_XBUTTONUP, MAKEWPARAM(0, XBUTTON1), 0) != TRUE)
    {
        return 46;
    }
    if (ShortcutKey('K', true, true, true) != "Ctrl+Alt+Shift+K" ||
        ShortcutKey(VK_F2, true, true, false) != "Ctrl+Alt+F2" || !ShortcutKey(VK_SHIFT, false, false, true).Empty())
    {
        return 42;
    }
    SetWindowPos(_main, nullptr, 0, 0, 1280, 800, SWP_NOZORDER | SWP_NOACTIVATE);
    SetWindowPos(_shortcuts, nullptr, 680, 180, 550, 440, SWP_NOZORDER | SWP_NOACTIVATE);
    if (Hit(_shortcuts, 25, 16) != HTCLIENT || Hit(_shortcuts, 200, 16) != HTCAPTION)
    {
        return 43;
    }
    Drag(_shortcuts, MAKELPARAM(30, 15), _main, { 400, 260 });
    if (IsWindow(_shortcuts) || !IsWindow(_main))
    {
        return 44;
    }
    SendMessageW(_main, WM_LBUTTONDBLCLK, MK_LBUTTON, MAKELPARAM(240 + _sceneWidth + _width("Preview"), 64));
    const auto _detached = OwnedPanel(_main, L"Shortcuts");
    if (!_detached)
    {
        return 45;
    }
    SendMessageW(_detached, WM_CLOSE, 0, 0);
    SendMessageW(_main, WM_KEYDOWN, VK_F5, 0);
    SendMessageW(_main, WM_KEYDOWN, VK_F10, 0);
    if (GetCapture() != _main)
    {
        return 35;
    }
    SendMessageW(_main, WM_KEYDOWN, VK_ESCAPE, 0);
    if (GetCapture() == _main)
    {
        return 36;
    }

    // NOTE: The first tab is just below the menu and toolbar of Workspace.fview.
    const auto _header = MAKELPARAM(30, 64);
    SetWindowPos(_main, nullptr, 0, 0, 1280, 800, SWP_NOZORDER | SWP_NOACTIVATE);
    if (Hit(_main, 30, 15) != HTCLIENT || Hit(_main, 550, 15) != HTCAPTION || Hit(_main, 1250, 15) != HTCLIENT ||
        Hit(_main, 2, 2) != HTTOPLEFT)
    {
        return 13;
    }
    using FlintEngine::Editor::PlaybackCommand;
    FlintEngine::List<PlaybackCommand> _commands;
    _editor.SetPlaybackHandler([&](PlaybackCommand command) { _commands.push_back(command); });
    const auto _click = [&](int x, int y)
    {
        SendMessageW(_main, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(x, y));
        SendMessageW(_main, WM_LBUTTONUP, 0, MAKELPARAM(x, y));
    };
    const auto _windowItem = [&](int row)
    {
        _click(125, 12);
        _click(125, 24 + row * 22 + 10);
    };
    _click(20, 12);
    _click(20, 24 + 4 * 22 + 10);
    const auto _buildTool = OwnedPanel(_main, L"Build");
    if (!_buildTool)
    {
        return 65;
    }
    SendMessageW(_buildTool, WM_CLOSE, 0, 0);
    _windowItem(3);
    const auto _layoutTool = OwnedPanel(_main, L"Layout");
    if (!_layoutTool)
    {
        return 61;
    }
    _windowItem(0);
    SendMessageW(_main, WM_KEYDOWN, VK_RIGHT, 0);
    SendMessageW(_main, WM_KEYDOWN, VK_UP, 0);
    SendMessageW(_main, WM_KEYDOWN, VK_RETURN, 0);
    if (GetCapture() == _main || !IsWindow(_layoutTool))
    {
        return 62;
    }
    _windowItem(2);
    SendMessageW(_main, WM_KEYDOWN, VK_RIGHT, 0);
    SendMessageW(_main, WM_KEYDOWN, VK_UP, 0);
    SendMessageW(_main, WM_KEYDOWN, VK_RETURN, 0);
    if (IsWindow(_layoutTool))
    {
        return 63;
    }
    _windowItem(4);
    const auto _packageTool = OwnedPanel(_main, L"Package");
    if (!_packageTool)
    {
        return 64;
    }
    RECT _packageBounds{};
    GetClientRect(_packageTool, &_packageBounds);
    const auto _packageAdd = MAKELPARAM(_packageBounds.right * 5 / 8, Docking::FLOATING_HEADER_HEIGHT + 15);
    const auto _timer = SetTimer(_packageTool, 901, 50, [](HWND owner, UINT, UINT_PTR, DWORD)
    {
        EnumThreadWindows(GetCurrentThreadId(), [](HWND dialog, LPARAM data) -> BOOL
        {
            wchar_t _class[64]{};
            GetClassNameW(dialog, _class, 64);
            if (FlintStd::wstring_view(_class) == L"#32770" && IsWindowVisible(dialog))
            {
                SetPropW(reinterpret_cast<HWND>(data), L"PackagePickerOpened", dialog);
                PostMessageW(dialog, WM_COMMAND, IDCANCEL, 0);
            }
            return TRUE;
        }, reinterpret_cast<LPARAM>(owner));
    });
    SendMessageW(_packageTool, WM_LBUTTONDOWN, MK_LBUTTON, _packageAdd);
    KillTimer(_packageTool, _timer);
    SendMessageW(_packageTool, WM_LBUTTONUP, 0, _packageAdd);
    if (!RemovePropW(_packageTool, L"PackagePickerOpened"))
    {
        return 66;
    }
    SendMessageW(_packageTool, WM_CLOSE, 0, 0);
    _click(605, 36);
    _click(60, 118);
    SendMessageW(_main, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(605, 36));
    if (GetCapture() != _main)
    {
        return 51;
    }
    SendMessageW(_main, WM_LBUTTONUP, 0, MAKELPARAM(640, 36));
    _click(640, 36);
    _click(605, 36);
    _click(675, 36);
    _click(640, 36);
    _click(675, 36);
    _click(640, 36);
    _click(605, 36);
    if (_commands != FlintEngine::List<PlaybackCommand>{ PlaybackCommand::Play, PlaybackCommand::Pause, PlaybackCommand::Step,
                                                   PlaybackCommand::Resume, PlaybackCommand::Stop })
    {
        return 52;
    }
    _editor.SetPlaybackHandler({});

    // NOTE: At minimum width only one tab fits. Select the hidden Hierarchy from List.
    SetWindowPos(_main, nullptr, 0, 0, 560, 600, SWP_NOZORDER | SWP_NOACTIVATE);
    SendMessageW(_main, WM_RBUTTONDOWN, MK_RBUTTON, _header);
    for (auto key : { VK_UP, VK_RIGHT, VK_DOWN, VK_RETURN })
    {
        SendMessageW(_main, WM_KEYDOWN, key, 0);
    }
    SendMessageW(_main, WM_RBUTTONDOWN, MK_RBUTTON, _header);
    for (auto key : { VK_UP, VK_UP, VK_RIGHT, VK_RETURN })
    {
        SendMessageW(_main, WM_KEYDOWN, key, 0);
    }
    SendMessageW(_main, WM_LBUTTONDBLCLK, MK_LBUTTON, _header);
    if (!OwnedPanel(_main, L"Hierarchy"))
    {
        return 53;
    }
    SendMessageW(_main, WM_KEYDOWN, VK_F5, 0);
    SetWindowPos(_main, nullptr, 0, 0, 1280, 800, SWP_NOZORDER | SWP_NOACTIVATE);

    // NOTE: Add another Hierarchy, float the copy, then float the original too.
    SendMessageW(_main, WM_RBUTTONDOWN, MK_RBUTTON, _header);
    for (auto key : { VK_DOWN, VK_DOWN, VK_RIGHT, VK_RETURN })
    {
        SendMessageW(_main, WM_KEYDOWN, key, 0);
    }
    SendMessageW(_main, WM_LBUTTONDBLCLK, MK_LBUTTON, MAKELPARAM(_hierarchyWidth + 12, 64));
    const auto _copy = OwnedPanel(_main, L"Hierarchy");
    if (!_copy)
    {
        return 49;
    }
    SendMessageW(_main, WM_LBUTTONDBLCLK, MK_LBUTTON, _header);
    // Both panels must exist regardless of the foreground window's Z order.
    if (!IsWindow(_copy) || !OwnedPanel(_main, L"Hierarchy", _copy))
    {
        return 50;
    }
    SendMessageW(_main, WM_KEYDOWN, VK_F5, 0);
    SendMessageW(_main, WM_LBUTTONDBLCLK, MK_LBUTTON, _header);
    const auto _first = OwnedPanel(_main, L"Hierarchy");
    if (!_first)
    {
        return 2;
    }
    for (auto window : { _main, _first })
    {
        DWM_WINDOW_CORNER_PREFERENCE _preference{};
        if (SUCCEEDED(
                DwmGetWindowAttribute(window, DWMWA_WINDOW_CORNER_PREFERENCE, &_preference, sizeof(_preference))) &&
            _preference != DWMWCP_ROUND)
        {
            return 14;
        }
    }
    RECT _frame{}, _client{};
    GetWindowRect(_first, &_frame);
    GetClientRect(_first, &_client);
    POINT _origin{};
    ClientToScreen(_first, &_origin);
    const auto _hit = [&](LONG x, LONG y)
    { return SendMessageW(_first, WM_NCHITTEST, 0, MAKELPARAM(_origin.x + x, _origin.y + y)); };
    if (_origin.y != _frame.top || _hit(30, 16) != HTCLIENT || _hit(180, 16) != HTCAPTION ||
        _hit(_client.right - 20, 16) != HTCLIENT || _hit(180, 2) != HTTOP || _hit(2, 2) != HTTOPLEFT)
    {
        return 11;
    }
    SendMessageW(_first, WM_LBUTTONDBLCLK, MK_LBUTTON, MAKELPARAM(25, 12));
    if (IsWindow(_first) || !IsWindow(_main))
    {
        return 3;
    }

    SendMessageW(_main, WM_LBUTTONDOWN, MK_LBUTTON, _header);
    SendMessageW(_main, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(200, -40));
    const auto _preview = OwnedPanel(_main, L"Hierarchy");
    RECT _before{}, _after{};
    if (!_preview || !GetWindowRect(_preview, &_before) || GetCapture() != _main)
    {
        return 21;
    }
    SendMessageW(_main, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(320, -40));
    if (!GetWindowRect(_preview, &_after) || _before.left == _after.left)
    {
        return 22;
    }
    SendMessageW(_main, WM_KEYDOWN, VK_ESCAPE, 0);
    if (IsWindow(_preview) || GetCapture() == _main)
    {
        return 23;
    }

    SendMessageW(_main, WM_LBUTTONDOWN, MK_LBUTTON, _header);
    SendMessageW(_main, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(-40, 120));
    const auto _outline = OwnedPanel(_main, L"Hierarchy");
    if (!_outline || !GetWindowRect(_outline, &_before))
    {
        return 24;
    }
    SendMessageW(_main, WM_LBUTTONUP, 0, MAKELPARAM(-40, 120));
    const auto _second = OwnedPanel(_main, L"Hierarchy");
    if (!_second || IsWindow(_outline) || !GetWindowRect(_second, &_after) || !EqualRect(&_before, &_after))
    {
        return 4;
    }
    SetWindowPos(_second, nullptr, 700, 200, 410, 410, SWP_NOZORDER | SWP_NOACTIVATE);
    SendMessageW(_second, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(20, 10));
    SendMessageW(_second, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(130, 100));
    const auto _moving = FindWindowW(L"FlintDetachPreview", L"Hierarchy");
    if (!_moving || GetWindow(_moving, GW_OWNER) != _main || !GetWindowRect(_moving, &_before) ||
        _before.right - _before.left != 410 || _before.bottom - _before.top != 410)
    {
        return 25;
    }
    SendMessageW(_second, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(150, -300));
    if (!GetWindowRect(_moving, &_before))
    {
        return 26;
    }
    SendMessageW(_second, WM_LBUTTONUP, 0, MAKELPARAM(150, -300));
    if (IsWindow(_moving) || !GetWindowRect(_second, &_after) || !EqualRect(&_before, &_after))
    {
        return 27;
    }
    POINT _target{ 400, 260 };
    ClientToScreen(_main, &_target);
    ScreenToClient(_second, &_target);
    SendMessageW(_second, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(20, 10));
    SendMessageW(_second, WM_LBUTTONUP, 0, MAKELPARAM(_target.x, _target.y));
    if (IsWindow(_second))
    {
        return 5;
    }

    SendMessageW(_main, WM_KEYDOWN, VK_F5, 0);
    SendMessageW(_main, WM_LBUTTONDBLCLK, MK_LBUTTON, _header);
    const auto _third = OwnedPanel(_main, L"Hierarchy");
    if (!_third)
    {
        return 6;
    }
    GetClientRect(_third, &_client);
    const auto _close = MAKELPARAM(_client.right - 20, 18);
    SendMessageW(_third, WM_LBUTTONDOWN, MK_LBUTTON, _close);
    SendMessageW(_third, WM_LBUTTONUP, 0, MAKELPARAM(180, 80));
    if (!IsWindow(_third))
    {
        return 12;
    }
    SendMessageW(_third, WM_LBUTTONDOWN, MK_LBUTTON, _close);
    SendMessageW(_third, WM_LBUTTONUP, 0, _close);
    if (IsWindow(_third) || !IsWindow(_main))
    {
        return 7;
    }

    SendMessageW(_main, WM_LBUTTONDBLCLK, MK_LBUTTON, _header);
    if (OwnedPanel(_main, L"Hierarchy"))
    {
        return 65;
    }
    SendMessageW(_main, WM_KEYDOWN, VK_F5, 0);
    SendMessageW(_main, WM_LBUTTONDBLCLK, MK_LBUTTON, _header);
    const auto _fourth = OwnedPanel(_main, L"Hierarchy");
    if (!_fourth)
    {
        return 8;
    }
    SendMessageW(_main, WM_KEYDOWN, VK_F5, 0);
    if (IsWindow(_fourth))
    {
        return 9;
    }
    SendMessageW(_main, WM_LBUTTONDBLCLK, MK_LBUTTON, _header);
    const auto _host = OwnedPanel(_main, L"Hierarchy");
    if (!_host)
    {
        return 15;
    }
    SetWindowPos(_host, nullptr, 600, 200, 600, 400, SWP_NOZORDER | SWP_NOACTIVATE);
    Drag(_main, _header, _host, { 300, 200 });
    if (OwnedPanel(_main, L"Hierarchy  |  Scene") != _host || Hit(_host, _secondTab, 16) != HTCLIENT ||
        Hit(_host, 330, 16) != HTCAPTION)
    {
        return 16;
    }
    SendMessageW(_host, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(_secondTab, 16));
    SendMessageW(_host, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM(150, -300));
    const auto _split = OwnedPanel(_main, L"Scene");
    if (!_split || _split == _host)
    {
        return 28;
    }
    SendMessageW(_host, WM_KEYDOWN, VK_ESCAPE, 0);
    if (IsWindow(_split) || OwnedPanel(_main, L"Hierarchy  |  Scene") != _host)
    {
        return 29;
    }
    SendMessageW(_main, WM_LBUTTONDBLCLK, MK_LBUTTON, _header);
    const auto _previewView = OwnedPanel(_main, L"Preview");
    if (!_previewView)
    {
        return 17;
    }
    SetWindowPos(_previewView, nullptr, 20, 200, 400, 400, SWP_NOZORDER | SWP_NOACTIVATE);
    Drag(_previewView, MAKELPARAM(30, 15), _host, { 580, 200 });
    if (IsWindow(_previewView) || Hit(_host, 330, 16) != HTCLIENT)
    {
        return 18;
    }
    SendMessageW(_host, WM_LBUTTONDBLCLK, MK_LBUTTON, MAKELPARAM(330, 16));
    if (!IsWindow(_host) || Hit(_host, 330, 16) != HTCAPTION)
    {
        return 19;
    }
    const auto _closeTab = [](HWND window, LPARAM point)
    {
        SendMessageW(window, WM_RBUTTONDOWN, MK_RBUTTON, point);
        SendMessageW(window, WM_KEYDOWN, VK_DOWN, 0);
        SendMessageW(window, WM_KEYDOWN, VK_RETURN, 0);
    };
    const auto _firstTab = MAKELPARAM(24, 19);
    _closeTab(_host, _firstTab);
    if (OwnedPanel(_main, L"Scene") != _host)
    {
        return 39;
    }
    SendMessageW(_host, WM_RBUTTONDOWN, MK_RBUTTON, _firstTab);
    RECT _context{};
    if (!GetWindowRect(_popup, &_context) || GetCapture() != _host)
    {
        return 47;
    }
    POINT _add{ _context.left + 14, _context.bottom - 10 };
    ScreenToClient(_host, &_add);
    SendMessageW(_host, WM_MOUSEMOVE, 0, MAKELPARAM(_add.x, _add.y));
    RECT _submenu{};
    if (!GetWindowRect(OwnedPanel(_main, L"Flint Submenu"), &_submenu))
    {
        return 48;
    }
    POINT _item{ _submenu.left + 14, _submenu.top + 10 };
    ScreenToClient(_host, &_item);
    SendMessageW(_host, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(_item.x, _item.y));
    if (OwnedPanel(_main, L"Hierarchy  |  Scene") != _host)
    {
        return 38;
    }
    _closeTab(_host, MAKELPARAM(Docking::FLOATING_INSET + _sceneWidth + 15, 19));
    _closeTab(_host, _firstTab);
    if (IsWindow(_host) || !IsWindow(_main))
    {
        return 40;
    }
    const auto _restoreHierarchy = [&]()
    {
        SendMessageW(_main, WM_KEYDOWN, VK_F10, 0);
        SendMessageW(_main, WM_KEYDOWN, VK_LEFT, 0);
        SendMessageW(_main, WM_KEYDOWN, VK_DOWN, 0);
        SendMessageW(_main, WM_KEYDOWN, VK_RIGHT, 0);
        SendMessageW(_main, WM_KEYDOWN, VK_RETURN, 0);
    };
    _restoreHierarchy();
    _closeTab(_main, _header);
    SendMessageW(_main, WM_LBUTTONDBLCLK, MK_LBUTTON, _header);
    if (OwnedPanel(_main, L"Hierarchy"))
    {
        return 41;
    }
    _restoreHierarchy();
    SendMessageW(_main, WM_LBUTTONDBLCLK, MK_LBUTTON, _header);
    if (!OwnedPanel(_main, L"Hierarchy"))
    {
        return 20;
    }
    SendMessageW(_main, WM_CLOSE, 0, 0);
    return IsWindow(_main) ? 10 : 0;
}
