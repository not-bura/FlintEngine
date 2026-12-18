#include "Player.h"
#include "Infrastructure/IO/TextFile.h"
#include <stdexcept>

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show)
{
    using namespace FlintEngine;
    const bool _smoke = __argc > 1 && std::wstring_view(__wargv[1]) == L"--smoke";
    const int _file = _smoke ? 2 : 1;
    try
    {
        if (__argc > _file + 1)
        {
            throw std::runtime_error("Usage: player.exe [scene.flint]");
        }
        const auto _path = __argc > _file ? Path::FromNative(__wargv[_file])
                                         : IO::ExecutableDirectory().Join(UTF8Text("main.flint"));
        auto _data = Runtime::SceneData::Read(IO::ReadText(_path));
        if (!_data.active)
        {
            throw std::runtime_error("Expected an active scene.");
        }
        auto _window = Window::TryCreate(instance, _smoke ? SW_HIDE : show, UTF8String{ u8"Flint Player" }, 960, 540);
        if (!_window)
        {
            return 1;
        }
        return Play(*_window, std::move(_data), _smoke);
    }
    catch (const std::exception& error)
    {
        if (!_smoke)
        {
            MessageBoxA(nullptr, error.what(), "Flint Player", MB_ICONERROR);
        }
        return 1;
    }
}
