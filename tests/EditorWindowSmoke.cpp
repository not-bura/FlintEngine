#include <windows.h>
#include <dwmapi.h>
#include <string_view>

HWND CreateEditorWindow(HINSTANCE instance);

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

    HWND OwnedPanel(HWND owner, std::wstring_view title)
    {
        const auto _thread = GetCurrentThreadId();
        for (auto window = GetTopWindow(nullptr); window; window = GetWindow(window, GW_HWNDNEXT))
        {
            if (GetWindowThreadProcessId(window, nullptr) != _thread || GetWindow(window, GW_OWNER) != owner)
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
    const auto _main = CreateEditorWindow(GetModuleHandleW(nullptr));
    if (!_main)
    {
        return 1;
    }

    // NOTE: The first tab is just below the menu and toolbar of Workspace.ui.
    const auto _header = MAKELPARAM(30, 90);
    SetWindowPos(_main, nullptr, 0, 0, 1280, 800, SWP_NOZORDER | SWP_NOACTIVATE);
    if (Hit(_main, 30, 15) != HTCLIENT || Hit(_main, 550, 15) != HTCAPTION || Hit(_main, 1250, 15) != HTCLIENT ||
        Hit(_main, 2, 2) != HTTOPLEFT)
    {
        return 13;
    }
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
    SendMessageW(_main, WM_LBUTTONUP, 0, MAKELPARAM(-40, 120));
    const auto _second = OwnedPanel(_main, L"Hierarchy");
    if (!_second)
    {
        return 4;
    }
    SetWindowPos(_second, nullptr, 700, 200, 410, 410, SWP_NOZORDER | SWP_NOACTIVATE);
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
    if (OwnedPanel(_main, L"Hierarchy  |  Scene") != _host || Hit(_host, 190, 16) != HTCLIENT ||
        Hit(_host, 330, 16) != HTCAPTION)
    {
        return 16;
    }
    SendMessageW(_main, WM_LBUTTONDBLCLK, MK_LBUTTON, _header);
    const auto _game = OwnedPanel(_main, L"Game");
    if (!_game)
    {
        return 17;
    }
    SetWindowPos(_game, nullptr, 20, 200, 400, 400, SWP_NOZORDER | SWP_NOACTIVATE);
    Drag(_game, MAKELPARAM(30, 15), _host, { 580, 200 });
    if (IsWindow(_game) || Hit(_host, 360, 16) != HTCLIENT)
    {
        return 18;
    }
    SendMessageW(_host, WM_LBUTTONDBLCLK, MK_LBUTTON, MAKELPARAM(360, 16));
    if (!IsWindow(_host) || Hit(_host, 360, 16) != HTCAPTION)
    {
        return 19;
    }
    SendMessageW(_host, WM_CLOSE, 0, 0);
    SendMessageW(_main, WM_LBUTTONDBLCLK, MK_LBUTTON, _header);
    if (!OwnedPanel(_main, L"Hierarchy"))
    {
        return 20;
    }
    SendMessageW(_main, WM_CLOSE, 0, 0);
    return IsWindow(_main) ? 10 : 0;
}
