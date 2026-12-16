#include <windows.h>
#include <sal.h>

#include "GUI.h"

using namespace FlintEngine;

int WINAPI WinMain(_In_ HINSTANCE hInstance, _In_opt_ HINSTANCE, _In_ LPSTR lpCmdLine, _In_ int nCmdShow)
{
    GUI _instance{ hInstance };

    auto _rect = RECT{ 100, 100, 1060, 640 };

    if (auto _window = Window::TryCreate(hInstance, &_rect, nCmdShow))
    {
        const auto _result = _window->Run();
        return _result;
    }

    return 1;
}
