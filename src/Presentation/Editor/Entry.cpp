#include "Presentation/CLI/Batch.h"
#include "EditorHost.h"

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show)
{
    if (__argc > 1)
    {
        return FlintEngine::Editor::RunBatch(__argc, __wargv);
    }

    FlintEngine::Editor::EditorHost _host([]() { PostQuitMessage(0); });
    if (!_host.InitializeProjects())
    {
        return 1;
    }
    const auto _window = _host.CreateWindowHandle(instance);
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
