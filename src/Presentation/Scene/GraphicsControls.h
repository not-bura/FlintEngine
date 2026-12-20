#pragma once

#include <windows.h>
#include "Infrastructure/GL/RenderContext.h"

namespace FlintEngine::Presentation
{
    void ChangeGraphicsSettings(RenderContext& context, WPARAM key);
#ifdef _DEBUG
    void ShowDiagnostics(HWND window, const GraphicsSettings& settings, const DisplayInfo& display);
    void ShowGraphicsSettings(HWND window, const RenderContext& context);
#endif
}
