#pragma once
#include "Presentation/GUI.h"
#include "Runtime/SceneData.h"

namespace FlintEngine
{
    namespace Presentation
    {
        struct PlayerFrame;
    }

    using PlayerRenderer = std::function<void(const Presentation::PlayerFrame&, si4, si4)>;
    PlayerRenderer CreatePlayerRenderer(HWND handle);
    int Play(Window& window, Runtime::SceneData scene, bool smoke);
}
