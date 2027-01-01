#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Filesystem.h"
#include "Domain/Std/Streams.h"

#include "Player.h"
#include "PlayerScene.h"
#include "Infrastructure/IO/TextFile.h"
#include "Infrastructure/Script/NativeAPI.h"
#include <iostream>
#ifdef FLINT_SCRIPT_AOT
extern "C" __declspec(dllimport) float FLINT_SCRIPT_EXPORT(BackgroundBlue)(float);
#endif

namespace FlintEngine
{
    using namespace Presentation;

    int Play(Window& window, Runtime::SceneData scene, bool smoke)
    {
        try
        {
            Runtime::SceneProgram _program;
#ifdef FLINT_ONLY_2D
            if (!Runtime::Scene2D(scene.objects).Count())
            {
                throw FlintStd::runtime_error("This player requires a scene with 2D shapes.");
            }
#endif
#ifdef FLINT_SCENE_AOT
            _program = Runtime::SceneProgram(Script::Assembly::FromAOT());
#elif defined(FLINT_PLAYER_ASSEMBLY)
            const auto _root = IO::ExecutableDirectory();
            const auto _entryAssembly = _root.Native() / "Main.fassembly";
            if (FlintStd::filesystem::is_regular_file(_entryAssembly))
            {
                _program = Runtime::SceneProgram(Script::Assembly::Load(Path::FromNative(_entryAssembly)));
            }
            else
            {
                _program = Runtime::SceneProgram(Runtime::SceneObjects(scene.objects), _root.Join(UTF8Text("Scenes")));
            }
#endif
            PlayerScene _scene(FlintStd::move(scene), FlintStd::move(_program));
            const auto _handle = window.NativeHandle();
            const auto _render = CreatePlayerRenderer(_handle);
            const auto _start = GetTickCount64();
            const auto _frame = [&]()
            {
                RECT _area{};
                GetClientRect(_handle, &_area);
                if (_area.right <= 0 || _area.bottom <= 0)
                {
                    return;
                }
                const sf4 _seconds = (GetTickCount64() - _start) * 0.001f;
                auto& _data = _scene.Frame(_area.right, _area.bottom, _seconds);
#ifdef FLINT_SCRIPT_AOT
                _data.blue = FLINT_SCRIPT_EXPORT(BackgroundBlue)(_seconds);
#endif
                _render(_data, _area.right, _area.bottom);
            };
            if (smoke)
            {
                _frame();
                return 0;
            }
            return window.Run(_frame);
        }
        catch (const FlintStd::exception& error)
        {
            FlintStd::cerr << error.what() << '\n';
            throw;
        }
    }
}
