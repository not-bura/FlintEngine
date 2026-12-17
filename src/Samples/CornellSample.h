#pragma once

#include <windows.h>
#include "Infrastructure/GL/TraceScene.h"
#include "Infrastructure/GL/GraphicsSettings.h"

namespace FlintEngine::Samples
{
    bool HandleCornellKey(TraceScene& trace, ui4 key);
#ifdef _DEBUG
    void ShowCornell(HWND window, const TraceScene& trace, const DisplayInfo& display, float exposure);
#endif
}
