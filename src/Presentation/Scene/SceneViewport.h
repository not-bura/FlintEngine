#pragma once
#include "Domain/Std/Memory.h"

#include "Presentation/Scene/Viewport.h"
#include "Application/Scene/SceneProgram.h"

namespace FlintEngine::Presentation
{
    using Runtime::ViewportState;

    class SceneViewport final : public Runtime::Viewport
    {
    private:
        struct Impl;
        FlintStd::unique_ptr<Impl> m_impl;

    public:
        SceneViewport(HWND window, const Runtime::SceneObjects& source, bool embedded,
                      const ViewportState* simulation = nullptr);
        SceneViewport(HWND window, const Runtime::SceneObjects& source, Runtime::SceneProgram program);
        ~SceneViewport() override;
        bool ContinuousPreview() const override;
        bool Message(const MSG& message) override;
        void Navigate(float seconds) override;
        bool Frame(float seconds, bool interactive) override;
        bool Update(const Runtime::SceneObjects& source) override;
        size Pick(si4 x, si4 y) const override;
    };
}
