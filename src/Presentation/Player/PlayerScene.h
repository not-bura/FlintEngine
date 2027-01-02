#pragma once
#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Math.h"

#include "Presentation/Scene/SceneView.h"
#include "SceneGeometry.h"
#include "Infrastructure/GL/Renderer2D.h"
#include "Infrastructure/GL/Camera3D.h"
#include "Infrastructure/GL/Primitives.h"
#include "Presentation/Scene/Scene2D.h"
#include "Domain/Scene/SceneData.h"
#include <numbers>
#include <span>

namespace FlintEngine::Presentation
{
    struct BatchVertex
    {
        Vector3 position;
        Color01 color;
    };

    struct PlayerBatch
    {
        FlintEngine::List<BatchVertex> vertices;
        FlintEngine::Array<sf4, 4> parameters = decltype(parameters)::Filled(0.f);
    };

    struct PlayerFrame
    {
        PlayerBatch flat, mesh;
        sf4 blue = 0.14f;
    };

    class PlayerScene
    {
        Runtime::SceneObjects m_source;
        Runtime::SceneProgram m_program;
        SceneView m_view{ m_source };
        Runtime::SceneProgram::Callback m_update;
        Runtime::Scene2D m_shapes;
        Renderer2D m_draw;
        PlayerFrame m_frame;
        FlintEngine::Array<MeshData, 3> m_solids;
        FlintEngine::List<Matrix4x4> m_grid;
        FlintEngine::List<Vector3> m_terrain;
        FlintEngine::Array<Color01, 6> m_colors;
        FlintEngine::List<Color01> m_palette;
        sf4 m_last = 0.f;

        void MeshBatch(si4 width, si4 height)
        {
            Camera3D _camera;
            for (size i = 0; i < m_view.Objects().size(); ++i)
            {
                if (m_view.Objects()[i].Has("Camera"))
                {
                    const auto _pose = m_view.Pose(i);
                    constexpr auto RAD = FlintStd::numbers::pi_v<float> / 180;
                    _camera = { _pose.position.X, _pose.position.Y, _pose.position.Z,
                                _pose.rotation.Y * RAD, _pose.rotation.X * RAD };
                    break;
                }
            }
            const auto _f = 1.f / FlintStd::tan(_camera.verticalFov * 0.5f);
            constexpr sf4 NEAR_PLANE = 0.1f, FAR_PLANE = 1000.f;
            auto& _batch = m_frame.mesh;
            _batch.parameters = { _f * height / width, -_f, FAR_PLANE / (FAR_PLANE - NEAR_PLANE), -FAR_PLANE * NEAR_PLANE / (FAR_PLANE - NEAR_PLANE) };
            _batch.vertices.clear();
            const auto _view = _camera.View();
            const auto _model = [&](size i)
            {
                return _view * m_view.transforms.World(i) * Matrix4x4::Scale(0.5f, 0.5f, 0.5f);
            };
            constexpr ui4 CORNERS[]{ 0, 1, 3, 0, 3, 2, 4, 6, 7, 4, 7, 5,
                                     0, 2, 6, 0, 6, 4, 1, 5, 7, 1, 7, 3,
                                     2, 3, 7, 2, 7, 6, 0, 4, 5, 0, 5, 1 };
            const auto _cube = [&](const Matrix4x4& matrix)
            {
                for (ui4 j = 0; j < FlintStd::size(CORNERS); ++j)
                {
                    const auto _k = CORNERS[j];
                    const Vector3 _point{ _k & 1 ? 1.f : -1.f, _k & 2 ? 1.f : -1.f, _k & 4 ? 1.f : -1.f };
                    _batch.vertices.push_back({ matrix.TransformPoint(_point), m_colors[j / 6] });
                }
            };
            for (auto i : m_view.meshes)
            {
                _cube(_model(i));
            }
            for (auto i : m_view.grids)
            {
                const auto _grid = _view * m_view.ModelAt(i, 0, 0, { 19.2f, 10.5f, 1 });
                for (const auto& instance : m_grid)
                {
                    const auto _matrix = _grid.MultiplyAffine(instance);
                    const auto& _m = _matrix.values;
                    // NOTE: Cull boxes fully behind the camera before expanding them into the batch.
                    if (_m[14] + FlintStd::abs(_m[2]) + FlintStd::abs(_m[6]) + FlintStd::abs(_m[10]) >= NEAR_PLANE)
                    {
                        _cube(_matrix);
                    }
                }
            }
            for (auto i : m_view.terrain)
            {
                const auto _terrain = _view * m_view.ModelAt(i, 0, 0, { 19.2f, 10.8f, 1 });
                for (const auto& point : m_terrain)
                {
                    _batch.vertices.push_back({ _terrain.TransformPoint(point), { 0.38f, 0.73f, 0.45f, 1 } });
                }
            }
            for (auto i : m_view.floors)
            {
                const auto _matrix = _model(i);
                const auto _gray = m_program.Value("FloorIntensity", 0.55f);
                for (auto k : { 0, 1, 3, 0, 3, 2 })
                {
                    const auto _point = _matrix.TransformPoint({ k & 1 ? 1.f : -1.f, 0, k & 2 ? 1.f : -1.f });
                    _batch.vertices.push_back({ _point, { _gray, _gray, _gray, 1 } });
                }
            }
            for (size kind = 0; kind < m_solids.size(); ++kind)
            {
                for (auto i : m_view.primitives[kind])
                {
                    auto& _shape = m_solids[kind];
                    if (_shape.indices.empty())
                    {
                        _shape = kind == 0 ? MakeTorus() : kind == 1 ? MakeTetrahedron() : MakeCylinder();
                    }
                    const auto _matrix = _model(i);
                    for (auto j : _shape.indices)
                    {
                        _batch.vertices.push_back({ _matrix.TransformPoint(_shape.vertices[j].position), m_colors[kind] });
                    }
                }
            }
        }

    public:
        PlayerScene(Runtime::SceneData data, Runtime::SceneProgram program)
            : m_source(FlintStd::move(data.objects))
            , m_program(FlintStd::move(program))
            , m_update(m_program.BindContext("UpdateEntity"))
            , m_shapes(m_source.Read())
            , m_colors{ Color01{ 0.3f, 0.7f, 1, 1 }, Color01{ 1, 0.5f, 0.2f, 1 }, Color01{ 0.2f, 0.8f, 0.7f, 1 },
                        Color01{ 0.2f, 0.8f, 0.7f, 1 }, Color01{ 1, 0.8f, 0.35f, 1 }, Color01{ 1, 0.8f, 0.35f, 1 } }
        {
            m_view.Sync(m_program);
            if (!m_view.grids.empty())
            {
                m_grid = GridModels(m_program);
            }
            if (!m_view.terrain.empty())
            {
                m_terrain = TerrainPoints(m_program);
            }
            if (const auto _face = m_program.BindContext("FaceColor"))
            {
                for (ui4 i = 0; i < 6; ++i)
                {
                    sf4 _rgb[]{ 1, 1, 1 };
                    _face(i < 2 ? i : i < 4 ? 2 : 3, { {}, _rgb });
                    m_colors[i] = { _rgb[0], _rgb[1], _rgb[2], 1 };
                }
            }
            if (m_program.BindContext("ColorRed"))
            {
                for (ui4 i = 0; i < 256; ++i)
                {
                    m_palette.emplace_back(m_program.Value("ColorRed", 1, i), m_program.Value("ColorGreen", 1, i),
                                           m_program.Value("ColorBlue", 1, i), m_program.Value("ColorAlpha", 1, i));
                }
            }
        }

        PlayerScene(const PlayerScene&) = delete;
        PlayerScene& operator = (const PlayerScene&) = delete;

        PlayerFrame& Frame(si4 width, si4 height, sf4 seconds)
        {
            if (m_update)
            {
                const FlintEngine::Array<ui1, 256> _keys{};
                m_view.Animate(m_update, seconds, FlintStd::min(seconds - m_last, 0.1f), _keys);
                m_shapes.Sync(m_view.Objects(), m_view.transforms);
            }
            m_last = seconds;
            m_frame.blue = m_program.Value("BackgroundBlue", 0.14f, seconds);
            auto& _flat = m_frame.flat;
            _flat.parameters = { 2.f / width, 2.f / height, 0, 0 };
            _flat.vertices.clear();
            m_draw.Clear();
            m_shapes.Draw(m_draw, width, height, m_palette);
            for (auto i : m_draw.Indices())
            {
                const auto& _vertex = m_draw.Vertices()[i];
                _flat.vertices.push_back({ { _vertex.position.x, _vertex.position.y, 0 }, _vertex.color });
            }
#ifndef FLINT_ONLY_2D
            MeshBatch(width, height);
#endif
            return m_frame;
        }
    };
}
