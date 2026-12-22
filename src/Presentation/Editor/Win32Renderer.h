#pragma once
#include "Domain/Std/Memory.h"

#include "EditorRenderer.h"
#include <windows.h>

namespace FlintEngine::Editor
{
    FlintStd::unique_ptr<Surface> CreateVulkanSurface(HWND window);
    FlintStd::unique_ptr<TextRasterizer> CreateDirectWriteRasterizer();

    inline FlintStd::unique_ptr<EditorRenderer> CreateWindowRenderer(HWND window)
    {
        return FlintStd::make_unique<EditorRenderer>(CreateVulkanSurface(window), CreateDirectWriteRasterizer());
    }
}
