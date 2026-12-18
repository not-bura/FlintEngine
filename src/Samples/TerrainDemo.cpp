#include "TerrainDemo.h"
#include "MeshSamples.h"
#include "Infrastructure/GL/RenderContext.h"
#include <cmath>
#include <algorithm>

namespace FlintEngine::Samples
{
    namespace
    {
        constexpr ui4 tiles = 32;
        constexpr ui4 levels = 5;
        constexpr float width = 4.f;

        Vector3 Center(ui4 id)
        {
            return { (float(id % tiles) - 15.5f) * width, 0.f, (float(id / tiles) - 15.5f) * width };
        }

        float Height(float x, float z)
        {
            const float _ridge = std::sin(x * 0.61f + std::sin(z * 0.45f)) * std::cos(z * 0.67f);
            const float _detail = std::sin(2.7f * x + z) * std::cos(3.2f * z - x);
            return 1.05f * _ridge + 0.19f * _detail + 0.04f * std::sin(x * 8.f) * std::cos(z * 7.f);
        }

        GeometryPage LoadGeometry(ui4 id, ui4 level)
        {
            const auto _center = Center(id);
            const ui4 _cells = 8u << level;
            const ui4 _stride = _cells + 1;
            GeometryPage _page;
            _page.vertices.reserve(_stride * _stride);
            _page.indices.reserve(6 * _cells * _cells);

            for (ui4 j = 0; j <= _cells; ++j)
            {
                for (ui4 i = 0; i <= _cells; ++i)
                {
                    const float _u = float(i) / _cells;
                    const float _v = float(j) / _cells;
                    const float _x = (_u - 0.5f) * width;
                    const float _z = (_v - 0.5f) * width;
                    const float _wx = _center.X + _x;
                    const float _wz = _center.Z + _z;
                    float _h = Height(_wx, _wz);

                    // NOTE: Share the coarsest edge profile across neighboring LODs to avoid cracks.
                    if (i == 0 || i == _cells)
                    {
                        const float _a = std::floor(_wz * 2.f) * 0.5f;
                        _h = std::lerp(Height(_wx, _a), Height(_wx, _a + 0.5f), (_wz - _a) * 2.f);
                    }
                    else if (j == 0 || j == _cells)
                    {
                        const float _a = std::floor(_wx * 2.f) * 0.5f;
                        _h = std::lerp(Height(_a, _wz), Height(_a + 0.5f, _wz), (_wx - _a) * 2.f);
                    }

                    const float _dx = Height(_wx + 0.05f, _wz) - Height(_wx - 0.05f, _wz);
                    const float _dz = Height(_wx, _wz + 0.05f) - Height(_wx, _wz - 0.05f);
                    const float _light = std::clamp(0.76f + 2.7f * _dx + 1.9f * _dz, 0.32f, 1.f);
                    const float _t = std::clamp((_h + 0.85f) * 0.62f, 0.f, 1.f);
                    const Color01 _color{ (0.12f + 0.86f * _t) * _light, (0.46f + 0.38f * _t) * _light,
                                          (0.48f + 0.18f * _t) * _light, 1.f };
                    _page.vertices.push_back({ { _x, _h, _z }, _color, _u, _v });

                    if (i && j)
                    {
                        const ui4 _a = (j - 1) * _stride + i - 1;
                        const ui4 _b = _a + _stride;
                        _page.indices.insert(_page.indices.end(), { _a, _b, _a + 1, _a + 1, _b, _b + 1 });
                    }
                }
            }

            return _page;
        }

        std::vector<Color32> LoadTexture(ui4 id, ui4 level)
        {
            const ui4 _side = 32u << level;
            const auto _center = Center(id);
            std::vector<Color32> _pixels;
            _pixels.reserve(_side * _side);

            for (ui4 y = 0; y < _side; ++y)
            {
                for (ui4 x = 0; x < _side; ++x)
                {
                    const float _x = _center.X + ((x + 0.5f) / _side - 0.5f) * width;
                    const float _z = _center.Z + ((y + 0.5f) / _side - 0.5f) * width;
                    float _value = 217.f + 18.f * std::sin(11.f * _x + 4.f * std::sin(3.f * _z));

                    // NOTE: Omit frequencies that the requested mip cannot represent.
                    if (level >= 2)
                    {
                        _value += 12.f * std::cos(54.f * _z + 12.f * _x);
                    }
                    if (level >= 3)
                    {
                        _value += 7.f * std::sin(154.f * _x - 132.f * _z);
                    }

                    const auto _shade = static_cast<ui1>(_value);
                    _pixels.emplace_back(_shade, _shade, _shade, 255);
                }
            }

            return _pixels;
        }
    }

    static StreamSource CreateTerrain(RenderContext& context)
    {
        const Color01 _color{ 0.27f, 0.45f, 0.42f, 1.f };
        const Vertex3D _vertices[] = { { { -2, 0, -2 }, _color, 0, 0 },
                                       { { 2, 0, -2 }, _color, 1, 0 },
                                       { { 2, 0, 2 }, _color, 1, 1 },
                                       { { -2, 0, 2 }, _color, 0, 1 } };
        constexpr ui4 _indices[] = { 0, 2, 1, 0, 3, 2 };
        const auto _proxy = context.CreateMesh(_vertices, _indices);

        StreamSource _source;
        _source.loadGeometry = LoadGeometry;
        _source.loadTexture = LoadTexture;
        _source.clusters.reserve(tiles * tiles);
        constexpr float _errors[] = { 0.24f, 0.085f, 0.023f, 0.006f, 0.f };
        for (ui4 i = 0; i < tiles * tiles; ++i)
        {
            StreamCluster _cluster{ Center(i), 3.15f, _proxy };
            for (ui4 level = 0; level < levels; ++level)
            {
                const ui4 _n = 8u << level;
                _cluster.geometry.push_back({ _errors[level], (_n + 1) * (_n + 1), _n * _n * 6 });
                _cluster.texture.push_back({ 32u << level, 32u << level });
            }

            _source.clusters.push_back(std::move(_cluster));
        }

        return _source;
    }

    void DrawTerrain(RenderContext& context, std::unique_ptr<StreamingScene>& scene, Renderer3D& draw, Camera3D& camera,
                     bool manual, float distance, const SceneView* project)
    {
        if (!scene)
        {
            scene = std::make_unique<StreamingScene>(context, CreateTerrain(context));
        }

        draw.camera.farPlane = 25.f;
        if (!manual)
        {
            camera.x = 12.f * std::sin(0.23f * distance);
            camera.y = 4.f;
            camera.z = 24.f * std::sin(0.13f * distance);
            camera.pitch = 0.48f;
        }

        draw.camera.verticalFov = camera.verticalFov;
        auto _view = camera.View();
        if (project && !project->Objects().empty())
        {
            const auto _terrain = std::ranges::find_if(project->Objects(), [](const SceneObject& object)
            {
                return object.Has("Terrain");
            });
            if (_terrain == project->Objects().end())
            {
                return;
            }
            const auto _index = static_cast<size>(_terrain - project->Objects().begin());
            _view = _view.MultiplyAffine(project->ModelAt(_index, 0, 0, { 19.2f, 10.8f, 1 }));
        }
        scene->Draw(draw, _view, context.GetSettings().streaming);
    }
}
