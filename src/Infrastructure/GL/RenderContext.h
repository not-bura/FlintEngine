#pragma once
#include "Domain/Color/Color.h"
#include "GraphicsSettings.h"
#include <memory>
#include <span>

struct HWND__;

namespace FlintEngine
{
    namespace RenderGraph
    {
        class DynamicGraph;
    }

    class Renderer2D;
    struct MaskVertex;
    class Renderer3D;
    struct TraceScene;
    struct Vertex3D;
    struct Matrix4x4;
    enum class InstanceHandle : ui8;
    enum class MeshHandle : ui8;
    enum class TextureHandle : ui8;

    struct MaskBatch
    {
        TextureHandle m_atlas;
        std::span<const MaskVertex> m_vertices;
        std::span<const ui4> m_indices;
    };

    enum class TargetFormat
    {
        RGBA16Float,
        RGBA8Unorm,
        R8Unorm,
        R16Float,
        RG16Float
    };

    enum class PostStage
    {
        Fragment,
        Compute
    };

    enum class PostShader : ui8
    {
        Invalid = 0
    };

    enum class PostInput
    {
        Color,
        RequireGBuffer
    };

    struct PostPass
    {
        PostShader m_shader;
        float m_parameters[4]{};
        PostInput m_input = PostInput::Color;

        constexpr bool Supports(bool deferred) const noexcept
        {
            return m_input == PostInput::Color || (deferred && m_input == PostInput::RequireGBuffer);
        }
    };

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
        InstanceHandle CreateInstances(std::span<const Matrix4x4> models);
        void DestroyInstances(InstanceHandle instances);

        PostShader CreatePostShader(std::span<const ui4> spirv, TargetFormat format = TargetFormat::RGBA16Float,
                                    PostStage stage = PostStage::Fragment);
        void DestroyPostShader(PostShader shader);

        MeshHandle CreateMesh(std::span<const Vertex3D> vertices, std::span<const ui4> indices);
        void DestroyMesh(MeshHandle mesh);

        // NOTE: Submit one complete frame. Returns false when presentation is unavailable.
        bool Render(Color01 background, const Renderer2D& batch);
        bool Render(Color01 background, std::span<const Renderer2D> passes);
        bool Render(Color01 background, std::span<const Renderer2D> scene, CompositeEffect effect,
                    std::span<const Renderer2D> overlays, const Renderer3D* opaque = nullptr,
                    const TraceScene* trace = nullptr, std::span<const PostPass> post = {},
                    RenderGraph::DynamicGraph* graph = nullptr, const MaskBatch* masks = nullptr);
    };
}
