#include "GUI.h"

using namespace FlintEngine;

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

std::optional<Window> Window::TryCreate(const HINSTANCE instance, const LPRECT rect, const int showCommand)
{
    const auto _className = UTF8String{ "FlintEngine Class" };
    const auto _windowName = UTF8String{ "FlintEngine Window" };
    const auto _menuName = UTF8String{ "FlintEngine Menu" };
    const auto _icon = LoadIcon(nullptr, IDI_APPLICATION);

    WNDCLASSEX _wcex;
    _wcex.cbSize = sizeof(WNDCLASSEX);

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

    _wcex.hIconSm = _icon;

    if (false == RegisterClassEx(&_wcex))
    {
        MessageBox(nullptr, "Failed Subscribe Window", nullptr, MB_OK);
        return std::nullopt;
    }

    DWORD _style = WS_OVERLAPPEDWINDOW;

    AdjustWindowRectEx(rect, _style, false, WS_EX_APPWINDOW);
    const HWND _handle =
        CreateWindowEx(WS_EX_APPWINDOW, _className, _windowName, _style, rect->left, rect->top,
                       rect->right - rect->left, rect->bottom - rect->top, nullptr, nullptr, instance, nullptr);

    if (nullptr == _handle)
    {
        MessageBox(nullptr, "Failed Create Window", nullptr, MB_OK);
        return std::nullopt;
    }

    ShowWindow(_handle, showCommand);
    UpdateWindow(_handle);

    return Window{ _handle, _className, _windowName, _menuName };
}

int Window::Run(const std::function<bool(const MSG&)>& onMessage, const std::function<void()>& onFrame)
{
    MSG _message{};
    while (true)
    {
        while (PeekMessage(&_message, nullptr, 0, 0, PM_REMOVE))
        {
            if (_message.message == WM_QUIT)
            {
                return int(_message.wParam);
            }

            if (!onMessage(_message))
            {
                TranslateMessage(&_message);
                DispatchMessage(&_message);
            }
        }

        onFrame();
        if (IsIconic(m_handle))
        {
            WaitMessage();
        }
    }
}
