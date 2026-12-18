#pragma once
#include "Runtime/Viewport.h"
#include "Samples/SampleMode.h"

namespace FlintEngine::Samples
{
    using Runtime::Simulation;

    class SampleRuntime final : public Runtime::Viewport
    {
    private:
        struct Impl;
        std::unique_ptr<Impl> m_impl;

    public:
        SampleRuntime(HWND window, const Runtime::SceneObjects& source, bool embedded,
                      const Simulation* simulation = nullptr);
        ~SampleRuntime() override;
        bool ContinuousPreview() const override;
        bool Message(const MSG& message) override;
        void Navigate(float seconds) override;
        bool Frame(float seconds, bool interactive) override;
        bool Update(const Runtime::SceneObjects& source) override;
        size Pick(si4 x, si4 y) const override;
    };
}
