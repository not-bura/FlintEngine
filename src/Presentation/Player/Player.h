#pragma once
#include "Domain/Std/Values.h"

#include "Presentation/GUI.h"
#include "Domain/Scene/SceneData.h"

namespace FlintEngine
{
    namespace Presentation
    {
        struct PlayerFrame;
    }

    using PlayerRenderer = FlintStd::function<void(const Presentation::PlayerFrame&, si4, si4)>;
    PlayerRenderer CreatePlayerRenderer(HWND handle);
    int Play(Window& window, Runtime::SceneData scene, bool smoke);
}
