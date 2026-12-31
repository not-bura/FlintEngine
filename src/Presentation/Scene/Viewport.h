#pragma once
#include "Application/Scene/Simulation.h"
#include "Application/Scene/SceneObjects.h"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Memory.h"
#include <windows.h>

namespace FlintEngine::Runtime
{
    struct ViewportState : Simulation
    {
        // NOTE: Each Vulkan device applies the same material and sample changes, including late joiners.
        FlintEngine::List<ui4> commands;
    };

    class Viewport
    {
    public:
        virtual ~Viewport() = default;
        virtual bool Message(const MSG& message) = 0;
        virtual void Navigate(float seconds) = 0;
        virtual bool Frame(float seconds, bool interactive) = 0;
        virtual bool Update(const SceneObjects& source) = 0;
        virtual size Pick(si4 x, si4 y) const = 0;
        virtual bool ContinuousPreview() const = 0;
    };

    FlintStd::unique_ptr<Viewport> CreateViewport(HWND window, const SceneObjects& source,
                                                     bool embedded, const ViewportState* simulation);
    bool HandleInput(ViewportState& world, const MSG& message);
}
