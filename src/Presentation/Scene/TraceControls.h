#pragma once

#include <windows.h>
#include "TraceSettings.h"
#include "Runtime/SceneProgram.h"
#include "Infrastructure/GL/GraphicsSettings.h"

namespace FlintEngine::Presentation
{
#ifdef _DEBUG
    void ShowTrace(HWND window, const TraceSettings& trace, const DisplayInfo& display, float exposure);
#endif
}
