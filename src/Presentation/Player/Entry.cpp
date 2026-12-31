#include "Application/Scene/SceneSerializer.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Text.h"

#include "Player.h"
#include "Infrastructure/IO/TextFile.h"
#include <stdexcept>

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show)
{
    using namespace FlintEngine;
    const bool _smoke = __argc > 1 && FlintStd::wstring_view(__wargv[1]) == L"--smoke";
    const int _file = _smoke ? 2 : 1;
    try
    {
        if (__argc > _file + 1)
        {
            throw FlintStd::runtime_error("Usage: player.exe [scene.flint]");
        }
        const auto _path = __argc > _file ? Path::FromNative(__wargv[_file])
                                         : IO::ExecutableDirectory().Join(UTF8Text("main.flint"));
        auto _data = Runtime::SceneSerializer::Read(IO::ReadText(IO::StartupWorld(_path)));
        if (!_data.active)
        {
            throw FlintStd::runtime_error("Expected an active scene.");
        }
        auto _window = Window::TryCreate(instance, _smoke ? SW_HIDE : show, UTF8StringView{ u8"Flint Player" }, 960, 540);
        if (!_window)
        {
            return 1;
        }
        return Play(*_window, FlintStd::move(_data), _smoke);
    }
    catch (const FlintStd::exception& error)
    {
        if (!_smoke)
        {
            MessageBoxA(nullptr, error.what(), "Flint Player", MB_ICONERROR);
        }
        return 1;
    }
}
