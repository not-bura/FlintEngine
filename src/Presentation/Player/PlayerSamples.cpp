#include "Player.h"
#include "Samples/SampleRuntime.h"
#include <algorithm>
#include <stdexcept>

namespace FlintEngine
{
    int Play(Window& window, Runtime::SceneData scene, bool smoke)
    {
        if (!Samples::SampleMode(scene.objects))
        {
            throw std::runtime_error("Expected a Flint sample scene.");
        }
        const Runtime::SceneObjects _source(std::move(scene.objects));
        Samples::SampleRuntime _runtime(window.NativeHandle(), _source, false);
        if (smoke)
        {
            for (ui4 i = 0; i < 3; ++i)
            {
                if (_runtime.Frame(1.f / 60, true))
                {
                    return 0;
                }
            }
            return 1;
        }
        auto _last = GetTickCount64();
        return window.Run([&](const MSG& message) { return _runtime.Message(message); },
                          [&]()
                          {
                              const auto _now = GetTickCount64();
                              _runtime.Frame(float((std::min)(_now - _last, 100ULL)) * 0.001f, true);
                              _last = _now;
                          });
    }
}
