#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Memory.h"

#include "Player.h"
#include "Presentation/Scene/Viewport.h"
#ifdef FLINT_SCENE_AOT
#include "Presentation/Scene/SceneViewport.h"
#endif
#include <algorithm>
#include <stdexcept>

namespace FlintEngine
{
    int Play(Window& window, Runtime::SceneData scene, bool smoke)
    {
        const Runtime::SceneObjects _source(FlintStd::move(scene.objects));
#ifdef FLINT_SCENE_AOT
        Runtime::SceneProgram _program(Script::Assembly::FromAOT(), Runtime::SceneProgram::Module(_source));
        auto _runtime = FlintStd::make_unique<Presentation::SceneViewport>(window.NativeHandle(), _source, FlintStd::move(_program));
#else
        auto _runtime = Runtime::CreateViewport(window.NativeHandle(), _source, false, nullptr);
#endif
        if (smoke)
        {
            for (ui4 i = 0; i < 3; ++i)
            {
                if (_runtime->Frame(1.f / 60, true))
                {
                    return 0;
                }
            }
            return 1;
        }
        auto _last = GetTickCount64();
        return window.Run([&](const MSG& message) { return _runtime->Message(message); },
                          [&]()
                          {
                              const auto _now = GetTickCount64();
                              _runtime->Frame(float((FlintStd::min)(_now - _last, 100ULL)) * 0.001f, true);
                              _last = _now;
                          });
    }
}
