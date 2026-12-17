#include <windows.h>

HWND CreateEditorWindow(HINSTANCE instance);

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show)
{
    const auto _window = CreateEditorWindow(instance);
    if (!_window)
    {
        return 1;
    }
    ShowWindow(_window, show);
    MSG _message{};
    while (GetMessageW(&_message, nullptr, 0, 0) > 0)
    {
        TranslateMessage(&_message);
        DispatchMessageW(&_message);
    }
    return 0;
}
