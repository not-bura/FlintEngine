#pragma once
#include "Domain/Std/Containers.h"
#include "Domain/Std/Memory.h"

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
        TextureHandle atlas;
        FlintStd::span<const MaskVertex> vertices;
        FlintStd::span<const ui4> indices;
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
        PostShader shader;
        float parameters[4]{};
        PostInput input = PostInput::Color;

        constexpr bool Supports(bool deferred) const noexcept
        {
            return input == PostInput::Color || (deferred && input == PostInput::RequireGBuffer);
        }
    };

    enum class CompositeEffect
    {
        Copy,
        Grayscale
    };

    class RenderContext
    {
    private:
        struct State;
        FlintStd::unique_ptr<State> m_state;

    public:
        explicit RenderContext(HWND__* window);
        ~RenderContext();

        // NOTE: Changes take effect at the next frame boundary.
        bool SetSettings(const GraphicsSettings& settings) noexcept;
        GraphicsSettings GetSettings() const noexcept;
        DisplayInfo GetDisplayInfo() const noexcept;

        TextureHandle CreateTexture(ui4 width, ui4 height, FlintStd::span<const Color32> pixels);
        void DestroyTexture(TextureHandle texture);

        // NOTE: Each affine matrix maps one mesh instance to the batch's local space.
        InstanceHandle CreateInstances(FlintStd::span<const Matrix4x4> models);
        void DestroyInstances(InstanceHandle instances);

        PostShader CreatePostShader(FlintStd::span<const ui4> spirv, TargetFormat format = TargetFormat::RGBA16Float,
                                    PostStage stage = PostStage::Fragment);
        void DestroyPostShader(PostShader shader);

        MeshHandle CreateMesh(FlintStd::span<const Vertex3D> vertices, FlintStd::span<const ui4> indices);
        void DestroyMesh(MeshHandle mesh);

        // NOTE: Submit one complete frame. Returns false when presentation is unavailable.
        bool Render(Color01 background, const Renderer2D& batch);
        bool Render(Color01 background, FlintStd::span<const Renderer2D> passes);
        bool Render(Color01 background, FlintStd::span<const Renderer2D> scene, CompositeEffect effect,
                    FlintStd::span<const Renderer2D> overlays, const Renderer3D* opaque = nullptr,
                    const TraceScene* trace = nullptr, FlintStd::span<const PostPass> post = {},
                    RenderGraph::DynamicGraph* graph = nullptr, const MaskBatch* masks = nullptr);
    };
}
