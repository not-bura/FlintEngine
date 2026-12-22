#include "GUI.h"
#include "Application.h"

using namespace FlintEngine;

int WINAPI wWinMain(_In_ HINSTANCE instance, _In_opt_ HINSTANCE, _In_ PWSTR, _In_ int showCommand)
{
    const UTF8StringView _title{ u8"FlintEngine Window" };
    if (auto _window = Window::TryCreate(instance, showCommand, _title, 960, 540))
    {
        return RunApplication(*_window);
    }

    return 1;
}
