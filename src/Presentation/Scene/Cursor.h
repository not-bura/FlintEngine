#pragma once

#include "Domain/Scene/SceneObject.h"
#include <span>
#include <windows.h>

namespace FlintEngine
{
    class Renderer2D;
}

namespace FlintEngine::Presentation
{
    void DrawCursor(HWND window, Renderer2D& draw);
}
