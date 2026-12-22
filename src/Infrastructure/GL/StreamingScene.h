#pragma once
#include "Domain/Std/Containers.h"
#include "Domain/Std/Memory.h"
#include "Domain/Std/Values.h"

#include "Renderer3D.h"
#include "GraphicsSettings.h"
#include <functional>
#include <memory>

namespace FlintEngine
{
    class RenderContext;

    struct GeometryPage
    {
        FlintEngine::List<Vertex3D> vertices;
        FlintEngine::List<ui4> indices;
    };

    struct GeometryLevel
    {
        float error;
        ui4 vertexCount;
        ui4 indexCount;
    };

    struct TextureLevel
    {
        ui4 width;
        ui4 height;
    };

    struct StreamCluster
    {
        Vector3 center;
        float radius;
        MeshHandle proxy;
        // NOTE: Levels run from coarse to fine. Positions are relative to the bounding sphere center.
        FlintEngine::List<GeometryLevel> geometry;
        FlintEngine::List<TextureLevel> texture;
    };

    struct StreamSource
    {
        FlintEngine::List<StreamCluster> clusters;
        // NOTE: Loaders may run concurrently. They must own their inputs and never touch Vulkan.
        FlintStd::function<GeometryPage(ui4, ui4)> loadGeometry;
        FlintStd::function<FlintEngine::List<Color32>(ui4, ui4)> loadTexture;
    };

    struct StreamingStats
    {
        ui8 residentBytes = 0;
        ui8 uploadBytes = 0;
        ui8 triangles = 0;
        ui4 tested = 0;
        ui4 visible = 0;
        ui4 culled = 0;
        ui4 proxies = 0;
        ui4 textured = 0;
        ui4 pending = 0;
        ui4 evicted = 0;
        ui4 failed = 0;
    };

    class StreamingScene
    {
    private:
        struct State;
        FlintStd::unique_ptr<State> m_state;

    public:
        StreamingScene(RenderContext& context, StreamSource source);
        ~StreamingScene();

        // NOTE: Submit once per frame. The context and proxy meshes must outlive this scene.
        void Draw(Renderer3D& draw, const Matrix4x4& view, const StreamingSettings& settings);
        StreamingStats GetStats() const noexcept;
    };
}
