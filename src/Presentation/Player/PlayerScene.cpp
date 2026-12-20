#include "Player.h"
#include "Runtime/Viewport.h"
#include <algorithm>
#include <stdexcept>

namespace FlintEngine
{
    int Play(Window& window, Runtime::SceneData scene, bool smoke)
    {
        const Runtime::SceneObjects _source(std::move(scene.objects));
        auto _runtime = Runtime::CreateViewport(window.NativeHandle(), _source, false, nullptr);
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
                              _runtime->Frame(float((std::min)(_now - _last, 100ULL)) * 0.001f, true);
                              _last = _now;
                          });
    }
}
