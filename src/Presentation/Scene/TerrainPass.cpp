#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Math.h"

#include "TerrainPass.h"
#include "MeshPass.h"
#include "Infrastructure/GL/RenderContext.h"
#include <cmath>
#include <algorithm>

namespace FlintEngine::Presentation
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

        struct Heights
        {
            Runtime::SceneProgram::Callback height, tint;
            Color01 Color(sf4 h, sf4 dx, sf4 dz) const
            {
                sf4 _rgb[]{ 1, 1, 1 };
                if (tint)
                {
                    const sf4 _inputs[]{ dx, dz };
                    tint(h, { _inputs, _rgb });
                }
                return { _rgb[0], _rgb[1], _rgb[2], 1.f };
            }
            sf4 Evaluate(sf4 x, sf4 z) const
            {
                const sf4 _inputs[]{ z };
                return height ? height(x, { _inputs }) : 0.f;
            }
        };
        GeometryPage LoadGeometry(ui4 id, ui4 level, const Heights& heights)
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
                    float _h = heights.Evaluate(_wx, _wz);

                    // NOTE: Share the coarsest edge profile across neighboring LODs to avoid cracks.
                    if (i == 0 || i == _cells)
                    {
                        const float _a = FlintStd::floor(_wz * 2.f) * 0.5f;
                        _h = FlintStd::lerp(heights.Evaluate(_wx, _a), heights.Evaluate(_wx, _a + 0.5f), (_wz - _a) * 2.f);
                    }
                    else if (j == 0 || j == _cells)
                    {
                        const float _a = FlintStd::floor(_wx * 2.f) * 0.5f;
                        _h = FlintStd::lerp(heights.Evaluate(_a, _wz), heights.Evaluate(_a + 0.5f, _wz), (_wx - _a) * 2.f);
                    }

                    const float _dx = heights.Evaluate(_wx + 0.05f, _wz) - heights.Evaluate(_wx - 0.05f, _wz);
                    const float _dz = heights.Evaluate(_wx, _wz + 0.05f) - heights.Evaluate(_wx, _wz - 0.05f);
                    const auto _color = heights.Color(_h, _dx, _dz);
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

        FlintEngine::List<Color32> LoadTexture(ui4 id, ui4 level, const Runtime::SceneProgram::Callback& shade)
        {
            const ui4 _side = 32u << level;
            const auto _center = Center(id);
            FlintEngine::List<Color32> _pixels;
            _pixels.reserve(_side * _side);

            for (ui4 y = 0; y < _side; ++y)
            {
                for (ui4 x = 0; x < _side; ++x)
                {
                    const float _x = _center.X + ((x + 0.5f) / _side - 0.5f) * width;
                    const float _z = _center.Z + ((y + 0.5f) / _side - 0.5f) * width;
                    const sf4 _inputs[]{ _z, static_cast<sf4>(level) };
                    const auto _value = shade ? shade(_x, { _inputs }) : 255.f;
                    const auto _shade = static_cast<ui1>(FlintStd::clamp(_value, 0.f, 255.f));
                    _pixels.emplace_back(_shade, _shade, _shade, 255);
                }
            }

            return _pixels;
        }
    }

    static StreamSource CreateTerrain(RenderContext& context, const Runtime::SceneProgram& program)
    {
        const Heights _heights{ program.BindContext("Height"), program.BindContext("TerrainTint") };
        const auto _color = _heights.Color(0, 0, 0);
        const Vertex3D _vertices[] = { { { -2, 0, -2 }, _color, 0, 0 },
                                       { { 2, 0, -2 }, _color, 1, 0 },
                                       { { 2, 0, 2 }, _color, 1, 1 },
                                       { { -2, 0, 2 }, _color, 0, 1 } };
        constexpr ui4 _indices[] = { 0, 2, 1, 0, 3, 2 };
        const auto _proxy = context.CreateMesh(_vertices, _indices);

        StreamSource _source;
        _source.loadGeometry = [_heights](ui4 id, ui4 level) { return LoadGeometry(id, level, _heights); };
        _source.loadTexture = [_shade = program.BindContext("Shade")](ui4 id, ui4 level)
        { return LoadTexture(id, level, _shade); };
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

            _source.clusters.push_back(FlintStd::move(_cluster));
        }

        return _source;
    }

    TerrainPass::TerrainPass(RenderContext& context, const Runtime::SceneProgram& program)
        : m_context(context)
        , m_x(program.Bind("CameraX"))
        , m_y(program.Bind("CameraY"))
        , m_z(program.Bind("CameraZ"))
        , m_pitch(program.Bind("CameraPitch"))
        , m_far(program.Value("FarPlane", 25))
        , scene(context, CreateTerrain(context, program))
    {
    }
    void TerrainPass::Draw(Renderer3D& draw, Camera3D& camera, bool manual, sf4 distance, const SceneView& project)
    {
        draw.camera.farPlane = m_far;
        if (!manual)
        {
            camera.x = m_x(distance);
            camera.y = m_y(distance);
            camera.z = m_z(distance);
            camera.pitch = m_pitch(distance);
        }
        draw.camera.verticalFov = camera.verticalFov;
        auto _view = camera.View();
        for (auto _index : project.terrain)
        {
            const auto _model = project.ModelAt(_index, 0, 0, { 19.2f, 10.8f, 1 });
            scene.Draw(draw, _view.MultiplyAffine(_model), m_context.GetSettings().streaming);
        }
    }
}
