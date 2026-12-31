#include "Domain/Std/Containers.h"
#include "Domain/Std/Text.h"

#include "MeshPass.h"
#include <array>

namespace FlintEngine::Presentation
{
    static TextureHandle CreateChecker(RenderContext& context)
    {
        constexpr ui4 SIDE = 8;
        FlintEngine::List<Color32> _pixels;
        _pixels.reserve(SIDE * SIDE);

        for (ui4 y = 0; y < SIDE; ++y)
        {
            for (ui4 x = 0; x < SIDE; ++x)
            {
                const ui1 _value = (x + y) % 2 == 0 ? 255 : 64;
                _pixels.emplace_back(_value, _value, _value, 255);
            }
        }

        return context.CreateTexture(SIDE, SIDE, _pixels);
    }

    static MeshHandle CreateCube(RenderContext& context, const Runtime::SceneProgram& program)
    {
        const auto _color = program.BindContext("FaceColor");
        const auto _face = [&](sf4 side)
        {
            sf4 _rgb[]{ 1, 1, 1 };
            if (_color)
            {
                _color(side, { {}, _rgb });
            }
            return Color01{ _rgb[0], _rgb[1], _rgb[2], 1 };
        };
        const auto _front = _face(0);
        const auto _back = _face(1);
        const auto _side = _face(2);
        const auto _top = _face(3);
        const Vertex3D _vertices[] = {
            { { -1, -1, -1 }, _front, 0, 1 }, { { 1, -1, -1 }, _front, 1, 1 }, { { 1, 1, -1 }, _front, 1, 0 },
            { { -1, 1, -1 }, _front, 0, 0 },  { { -1, -1, 1 }, _back, 0, 1 },  { { 1, -1, 1 }, _back, 1, 1 },
            { { 1, 1, 1 }, _back, 1, 0 },     { { -1, 1, 1 }, _back, 0, 0 },   { { -1, -1, -1 }, _side, 0, 1 },
            { { -1, 1, -1 }, _side, 1, 1 },   { { -1, 1, 1 }, _side, 1, 0 },   { { -1, -1, 1 }, _side, 0, 0 },
            { { 1, -1, -1 }, _side, 0, 1 },   { { 1, 1, -1 }, _side, 1, 1 },   { { 1, 1, 1 }, _side, 1, 0 },
            { { 1, -1, 1 }, _side, 0, 0 },    { { -1, 1, -1 }, _top, 0, 1 },   { { 1, 1, -1 }, _top, 1, 1 },
            { { 1, 1, 1 }, _top, 1, 0 },      { { -1, 1, 1 }, _top, 0, 0 },    { { -1, -1, -1 }, _top, 0, 1 },
            { { 1, -1, -1 }, _top, 1, 1 },    { { 1, -1, 1 }, _top, 1, 0 },    { { -1, -1, 1 }, _top, 0, 0 }
        };

        // NOTE: Submit the far face after the near face to exercise depth testing at zero rotation.
        static constexpr ui4 INDICES[] = { 0,  1,  2,  0,  2,  3,  4,  5,  6,  4,  6,  7,  8,  9,  10, 8,  10, 11,
                                            12, 13, 14, 12, 14, 15, 16, 17, 18, 16, 18, 19, 20, 21, 22, 20, 22, 23 };

        return context.CreateMesh(_vertices, INDICES);
    }

    static InstanceHandle CreateGrid(RenderContext& context, const Runtime::SceneProgram& program)
    {
        const auto _radius = static_cast<si4>(program.Count("GridRadius", 1, 256));
        const auto _spacing = program.Value("GridSpacing", 1);
        const auto _width = program.Value("HalfWidth", 0.5f);
        const auto _ground = program.Value("Ground");
        const auto _sample = program.BindContext("InstanceHeight");
        FlintEngine::List<Matrix4x4> _models;
        _models.reserve((2 * _radius + 1) * (2 * _radius + 1));
        for (int z = -_radius; z <= _radius; ++z)
        {
            for (int x = -_radius; x <= _radius; ++x)
            {
                const sf4 _inputs[]{ static_cast<sf4>(z) };
                const auto _height = _sample ? _sample(static_cast<sf4>(x), { _inputs }) : 1.f;
                auto& _model = _models.emplace_back(Matrix4x4::Scale(_width, _height, _width));
                _model.SetTranslation(_spacing * x, _height + _ground, _spacing * z);
            }
        }
        return context.CreateInstances(_models);
    }

    void MeshPass::DrawGlass(Renderer3D& draw, const Matrix4x4& view)
    {
        constexpr Color01 WHITE_COLOR{ 1.f, 1.f, 1.f, 1.f };
        static const Vertex3D _vertices[]{ { { -0.5f, -0.5f, 0 }, WHITE_COLOR, 0, 0 },
                                           { { 0.5f, -0.5f, 0 }, WHITE_COLOR, 1, 0 },
                                           { { 0.5f, 0.5f, 0 }, WHITE_COLOR, 1, 1 },
                                           { { -0.5f, 0.5f, 0 }, WHITE_COLOR, 0, 1 } };
        static constexpr ui4 INDICES[]{ 0, 1, 2, 0, 2, 3 };
        const auto _pane = [&](float x, float z, Color01 color)
        {
            const auto _model = Matrix4x4::Translation(x, 0, z).MultiplyAffine(Matrix4x4::Scale(m_width, m_height, 1));
            Material _material;
            _material.tint = color;
            _material.shading = ShadingModel::Unlit;
            _material.blend = BlendMode::Alpha;
            draw.Mesh(_vertices, INDICES, view.MultiplyAffine(_model), _material);
        };

        if (m_panes.empty())
        {
            const auto _count = m_program.Count("PaneCount", 0, 64);
            for (ui4 i = 0; i < _count; ++i)
            {
                const auto _value = [&](UTF8StringView key) { return m_program.Value(key, 0, static_cast<sf4>(i)); };
                m_panes.push_back(
                    { _value("PaneX"),
                      _value("PaneZ"),
                      { _value("PaneRed"), _value("PaneGreen"), _value("PaneBlue"), _value("PaneAlpha") } });
            }
        }
        for (const auto& _item : m_panes)
        {
            _pane(_item.x, _item.z, _item.color);
        }
    }

    void MeshPass::Preview(Renderer3D& draw, const Camera3D& camera, const SceneView& scene)
    {
        if (m_cube == MeshHandle::Invalid)
        {
            m_cube = CreateCube(m_context, m_program);
        }

        const auto _view = camera.View();
        draw.camera.verticalFov = camera.verticalFov;
        if (m_glass)
        {
            DrawGlass(draw, _view);
        }
        for (auto i : scene.meshes)
        {
            const auto _model = scene.ModelAt(i, 0, 0, { 2, 2, 2 });
            draw.Mesh(m_cube, _view.MultiplyAffine(_model), m_material);
        }

        const Color01 _gray{ m_floor, m_floor, m_floor, 1.f };
        const Vertex3D _floor[]{ { { -0.5f, 0, -0.5f }, _gray },
                                 { { 0.5f, 0, -0.5f }, _gray },
                                 { { 0.5f, 0, 0.5f }, _gray },
                                 { { -0.5f, 0, 0.5f }, _gray } };
        static constexpr ui4 INDICES[]{ 0, 1, 2, 0, 2, 3 };
        for (auto i : scene.floors)
        {
            const auto _model = scene.ModelAt(i, 0, 0, { 1, 1, 1 });
            draw.Mesh(_floor, INDICES, _view.MultiplyAffine(_model));
        }
    }

    void MeshPass::Grid(Renderer3D& draw, const Camera3D& camera, const SceneView& scene)
    {
        if (m_cube == MeshHandle::Invalid)
        {
            m_cube = CreateCube(m_context, m_program);
        }
        if (m_grid == InstanceHandle::Invalid)
        {
            m_grid = CreateGrid(m_context, m_program);
        }

        draw.camera.farPlane = m_far;
        draw.camera.verticalFov = camera.verticalFov;
        for (auto i : scene.grids)
        {
            const auto _model = scene.ModelAt(i, 0, 0, { 19.2f, 10.5f, 1 });
            draw.Instances(m_cube, m_grid, camera.View().MultiplyAffine(_model), m_material);
        }
    }

    void MeshPass::Configure(bool glass, ui4 shading, ui4 texture)
    {
        m_glass = glass;
        m_material.shading = static_cast<ShadingModel>(shading);
        if (m_material.shading == ShadingModel::PBR)
        {
            m_material.metallic = m_program.Value("Metalness");
            m_material.roughness = m_program.Value("Roughness", 0.35f);
        }
        if (texture && m_checker == TextureHandle::None)
        {
            m_checker = CreateChecker(m_context);
        }
        m_material.texture = texture ? m_checker : TextureHandle::None;
        m_material.filter = texture == 2 ? TextureFilter::Linear : TextureFilter::Nearest;
    }
}
