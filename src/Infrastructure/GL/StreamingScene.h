#pragma once
#include "Renderer3D.h"
#include "GraphicsSettings.h"
#include <functional>
#include <memory>

namespace FlintEngine
{
    class RenderContext;

    struct GeometryPage
    {
        std::vector<Vertex3D> m_vertices;
        std::vector<ui4> m_indices;
    };

    struct GeometryLevel
    {
        float m_error;
        ui4 m_vertexCount;
        ui4 m_indexCount;
    };

    struct TextureLevel
    {
        ui4 m_width;
        ui4 m_height;
    };

    struct StreamCluster
    {
        Vector3 m_center;
        float m_radius;
        MeshHandle m_proxy;
        // NOTE: Levels run from coarse to fine. Positions are relative to the bounding sphere center.
        std::vector<GeometryLevel> m_geometry;
        std::vector<TextureLevel> m_texture;
    };

    struct StreamSource
    {
        std::vector<StreamCluster> m_clusters;
        // NOTE: Loaders may run concurrently. They must own their inputs and never touch Vulkan.
        std::function<GeometryPage(ui4, ui4)> m_loadGeometry;
        std::function<std::vector<Color32>(ui4, ui4)> m_loadTexture;
    };

    struct StreamingStats
    {
        ui8 m_residentBytes = 0;
        ui8 m_uploadBytes = 0;
        ui8 m_triangles = 0;
        ui4 m_tested = 0;
        ui4 m_visible = 0;
        ui4 m_culled = 0;
        ui4 m_proxies = 0;
        ui4 m_textured = 0;
        ui4 m_pending = 0;
        ui4 m_evicted = 0;
        ui4 m_failed = 0;
    };

    class StreamingScene
    {
        struct State;
        std::unique_ptr<State> m_state;

    public:
        StreamingScene(RenderContext& context, StreamSource source);
        ~StreamingScene();

        // NOTE: Submit once per frame. The context and proxy meshes must outlive this scene.
        void Draw(Renderer3D& draw, const Matrix4x4& view, const StreamingSettings& settings);
        StreamingStats GetStats() const noexcept;
    };
}
