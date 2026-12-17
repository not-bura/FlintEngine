#pragma once
#include "EditorRenderer.h"
#include <windows.h>

namespace FlintEngine::Editor
{
    std::unique_ptr<Surface> CreateVulkanSurface(HWND window);
    std::unique_ptr<TextRasterizer> CreateDirectWriteRasterizer();

    inline std::unique_ptr<EditorRenderer> CreateWindowRenderer(HWND window)
    {
        return std::make_unique<EditorRenderer>(CreateVulkanSurface(window), CreateDirectWriteRasterizer());
    }
}
