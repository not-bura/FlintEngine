#pragma once
#include "Domain/Color/Color.h"
#include "GraphicsSettings.h"
#include <memory>
#include <span>

struct HWND__;

namespace FlintEngine
{
    class Renderer2D;
    class Renderer3D;
    struct Vertex3D;
    struct ModelView;
    enum class InstanceHandle : ui8;
    enum class MeshHandle : ui8;
    enum class TextureHandle : ui8;

    enum class CompositeEffect
    {
        Copy,
        Grayscale
    };

    class RenderContext
    {
        struct State;
        std::unique_ptr<State> m_state;

    public:
        explicit RenderContext(HWND__* window);
        ~RenderContext();

        // NOTE: Changes take effect at the next frame boundary.
        bool SetSettings(const GraphicsSettings& settings) noexcept;
        GraphicsSettings GetSettings() const noexcept;
        DisplayInfo GetDisplayInfo() const noexcept;

        TextureHandle CreateTexture(ui4 width, ui4 height, std::span<const Color32> pixels);
        void DestroyTexture(TextureHandle texture);

        // NOTE: Each affine matrix maps one mesh instance to the batch's local space.
        InstanceHandle CreateInstances(std::span<const ModelView> models);
        void DestroyInstances(InstanceHandle instances);

        MeshHandle CreateMesh(std::span<const Vertex3D> vertices, std::span<const ui4> indices);
        void DestroyMesh(MeshHandle mesh);

        // NOTE: Submit one complete frame. Returns false when presentation is unavailable.
        bool Render(Color01 background, const Renderer2D& batch);
        bool Render(Color01 background, std::span<const Renderer2D> passes);
        bool Render(Color01 background, std::span<const Renderer2D> scene, CompositeEffect effect,
                    std::span<const Renderer2D> overlays, const Renderer3D* opaque = nullptr);
    };
}
