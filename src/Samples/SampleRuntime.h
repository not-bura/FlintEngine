#pragma once
#include "Application/Editor/SampleMode.h"
#include <memory>
#include <windows.h>

namespace FlintEngine::Samples
{
    struct Simulation
    {
        double elapsed = 0;
        double distance = 0;
        bool aligned = false;
        // NOTE: Each Vulkan device applies the same material and sample changes, including late joiners.
        std::vector<ui4> commands;

        void Advance(float seconds)
        {
            elapsed += seconds;
            if (!aligned)
            {
                distance += seconds;
            }
        }
    };

    class SampleRuntime
    {
    private:
        struct Impl;
        std::unique_ptr<Impl> m_impl;

    public:
        SampleRuntime(HWND window, const Editor::SceneSession& scene, bool embedded,
                      const Simulation* simulation = nullptr);
        ~SampleRuntime();
        bool Message(const MSG& message);
        void Navigate(float seconds);
        bool Frame(float seconds, bool interactive);
        bool Update(const Editor::SceneSession& scene);
        size Pick(si4 x, si4 y) const;
    };
}
