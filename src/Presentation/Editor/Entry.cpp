#include "Domain/Std/Text.h"

#include "Presentation/CLI/Batch.h"
#include "EditorHost.h"
#include <string_view>

namespace FlintEngine::Editor
{
    int RunViewPreview(HINSTANCE instance, int show, const wchar_t* path);
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show)
{
    if (__argc == 4 && FlintStd::wstring_view(__wargv[1]) == L"ui" && FlintStd::wstring_view(__wargv[2]) == L"preview")
    {
        return FlintEngine::Editor::RunViewPreview(instance, show, __wargv[3]);
    }
    const bool _project = __argc == 2 && (FlintStd::wstring_view(__wargv[1]).ends_with(L".flint") ||
        FlintStd::wstring_view(__wargv[1]).ends_with(L".fworld"));
    if (__argc > 1 && !_project)
    {
        return FlintEngine::Editor::RunBatch(__argc, __wargv);
    }

    FlintEngine::Editor::EditorHost _host([]() { PostQuitMessage(0); });
    if (!_host.InitializeProjects(_project ? __wargv[1] : nullptr))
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
