#include "Domain/Std/Containers.h"
#include "Domain/Collections/Span.hpp"
#include "Domain/Std/Memory.h"

#include "Win32Renderer.h"
#include "Infrastructure/GL/Material.h"
#include "Infrastructure/GL/RenderContext.h"

namespace FlintEngine::Editor
{
    class VulkanSurface final : public Surface
    {
    private:
        RenderContext m_context;
        TextureHandle m_atlas = TextureHandle::None;

    public:
        explicit VulkanSurface(HWND window)
            : m_context(window)
        {
        }

        void UpdateAtlas(si4 width, si4 height, Span<const Color32> pixels) override
        {
            const auto _next = m_context.CreateTexture(width, height, pixels);
            if (m_atlas != TextureHandle::None)
            {
                m_context.DestroyTexture(m_atlas);
            }
            m_atlas = _next;
        }

        bool Present(Span<const MaskVertex> vertices, Span<const ui4> indices) override
        {
            const MaskBatch _batch{ m_atlas, vertices, indices };
            return m_context.Render(Color01(Color32{ 15, 18, 23, 255 }), {}, CompositeEffect::Copy, {}, nullptr,
                                    nullptr, {}, nullptr, &_batch);
        }
    };

    FlintStd::unique_ptr<Surface> CreateVulkanSurface(HWND window)
    {
        return FlintStd::make_unique<VulkanSurface>(window);
    }
}
