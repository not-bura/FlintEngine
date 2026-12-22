#include "Domain/Std/Core.h"
#include "Domain/Std/Text.h"
#include "Domain/Std/Values.h"

#include "GUI.h"
#include <climits>
#include <string>
#include <utility>

using namespace FlintEngine;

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
    return DefWindowProcW(window, message, wParam, lParam);
}

Window::Window(HWND handle)
    : m_handle(handle)
{
}

Window::Window(Window&& other) noexcept
    : m_handle(FlintStd::exchange(other.m_handle, nullptr))
{
}

Window::~Window()
{
    if (m_handle && IsWindow(m_handle))
    {
        DestroyWindow(m_handle);
    }
}

FlintStd::optional<Window> Window::TryCreate(HINSTANCE instance, int showCommand, UTF8StringView title, si4 width, si4 height)
{
    if (width <= 0 || height <= 0 || title.size() > INT_MAX)
    {
        return FlintStd::nullopt;
    }

    // NOTE: A UTF8StringView may refer to a slice without a trailing zero.
    const auto _length = static_cast<int>(title.size());
    FlintStd::wstring _title(_length, L'\0');
    if (_length)
    {
        const auto _units = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, title.data(), _length, _title.data(), _length);
        if (!_units)
        {
            return FlintStd::nullopt;
        }
        _title.resize(_units);
    }

    WNDCLASSEXW _class{};
    _class.cbSize = sizeof(_class);
    _class.style = CS_HREDRAW | CS_VREDRAW;
    _class.lpfnWndProc = WindowProcedure;
    _class.hInstance = instance;
    _class.hIcon = LoadIconW(nullptr, MAKEINTRESOURCEW(32512));
    _class.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    _class.lpszClassName = L"FlintEngine Class";
    if (!RegisterClassExW(&_class) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS)
    {
        return FlintStd::nullopt;
    }

    RECT _rect{ 0, 0, width, height };
    if (!AdjustWindowRectEx(&_rect, WS_OVERLAPPEDWINDOW, FALSE, WS_EX_APPWINDOW))
    {
        return FlintStd::nullopt;
    }

    const auto _handle = CreateWindowExW(WS_EX_APPWINDOW, _class.lpszClassName, _title.c_str(), WS_OVERLAPPEDWINDOW,
                                        100 + _rect.left, 100 + _rect.top, _rect.right - _rect.left,
                                        _rect.bottom - _rect.top, nullptr, nullptr, instance, nullptr);
    if (!_handle)
    {
        return FlintStd::nullopt;
    }

    ShowWindow(_handle, showCommand);
    UpdateWindow(_handle);
    return Window{ _handle };
}

si4 Window::Run(const FlintStd::function<void()>& onFrame)
{
    return Run({}, onFrame);
}

si4 Window::Run(const FlintStd::function<bool(const MSG&)>& onMessage, const FlintStd::function<void()>& onFrame)
{
    MSG _message{};
    while (true)
    {
        while (PeekMessageW(&_message, nullptr, 0, 0, PM_REMOVE))
        {
            if (_message.message == WM_QUIT)
            {
                return static_cast<si4>(_message.wParam);
            }

            if (!onMessage || !onMessage(_message))
            {
                TranslateMessage(&_message);
                DispatchMessageW(&_message);
            }
        }

        if (IsIconic(m_handle))
        {
            WaitMessage();
            continue;
        }
        onFrame();
    }
}
