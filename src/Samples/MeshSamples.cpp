#include "MeshSamples.h"

namespace FlintEngine::Samples
{
    static TextureHandle CreateChecker(RenderContext& context)
    {
        constexpr ui4 _side = 8;
        std::vector<Color32> _pixels;
        _pixels.reserve(_side * _side);

        for (ui4 y = 0; y < _side; ++y)
        {
            for (ui4 x = 0; x < _side; ++x)
            {
                const ui1 _value = (x + y) % 2 == 0 ? 255 : 64;
                _pixels.emplace_back(_value, _value, _value, 255);
            }
        }

        return context.CreateTexture(_side, _side, _pixels);
    }

    static MeshHandle CreateCube(RenderContext& context)
    {
        constexpr Color01 _front{ 1, 0.35f, 0.12f, 1 };
        constexpr Color01 _back{ 0.18f, 0.38f, 1, 1 };
        constexpr Color01 _side{ 0.1f, 0.82f, 0.7f, 1 };
        constexpr Color01 _top{ 1, 0.8f, 0.32f, 1 };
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
        static constexpr ui4 _indices[] = { 0,  1,  2,  0,  2,  3,  4,  5,  6,  4,  6,  7,  8,  9,  10, 8,  10, 11,
                                            12, 13, 14, 12, 14, 15, 16, 17, 18, 16, 18, 19, 20, 21, 22, 20, 22, 23 };

        return context.CreateMesh(_vertices, _indices);
    }

    static InstanceHandle CreateCity(RenderContext& context)
    {
        // NOTE: An odd grid also exercises partial compute workgroups.
        std::vector<Matrix4x4> _models;
        _models.reserve(129 * 129);
        for (int z = -64; z <= 64; ++z)
        {
            for (int x = -64; x <= 64; ++x)
            {
                const float _height = 0.35f + float((x * x + 3 * z * z + x * z) % 17) * 0.08f;
                auto& _model = _models.emplace_back(Matrix4x4::Scale(0.62f, _height, 0.62f));
                _model.SetTranslation(2.f * x, _height - 1.8f, 2.f * z);
            }
        }
        return context.CreateInstances(_models);
    }

    Matrix4x4 Model(float yaw, float tilt, const Vector3& position)
    {
        auto _model = Matrix4x4::RotationX(tilt).MultiplyAffine(Matrix4x4::RotationY(yaw));
        _model.SetTranslation(position.X, position.Y, position.Z);
        return _model;
    }

    static void DrawCube(Renderer3D& draw, const Matrix4x4& view, MeshHandle mesh, float angle,
                         const Material& material)
    {
        const float _tilt = 0.4f * std::sin(angle * 0.5f);
        draw.Mesh(mesh, view.MultiplyAffine(Model(angle, _tilt, { 0, 0, 5 })), material);
    }

    static void DrawGlass(Renderer3D& draw, const Matrix4x4& view)
    {
        constexpr Color01 _white{ 1.f, 1.f, 1.f, 1.f };
        static const Vertex3D _vertices[]{ { { -1.6f, -0.8f, 0 }, _white, 0, 0 },
                                           { { 1.6f, -0.8f, 0 }, _white, 1, 0 },
                                           { { 1.6f, 0.8f, 0 }, _white, 1, 1 },
                                           { { -1.6f, 0.8f, 0 }, _white, 0, 1 } };
        static constexpr ui4 _indices[]{ 0, 1, 2, 0, 2, 3 };
        const auto _pane = [&](float x, float z, Color01 color)
        {
            const auto _model = Matrix4x4::Translation(x, 0, z);
            Material _material;
            _material.m_tint = color;
            _material.m_shading = ShadingModel::Unlit;
            _material.m_blend = BlendMode::Alpha;
            draw.Mesh(_vertices, _indices, view.MultiplyAffine(_model), _material);
        };

        // NOTE: Submit the near pane first to exercise sorting and opaque depth rejection.
        _pane(0.75f, 3.5f, { 0.1f, 0.8f, 1.f, 0.45f });
        _pane(1.9f, 6.5f, { 1.f, 0.2f, 0.6f, 0.55f });
    }

    void MeshSamples::Preview(Renderer3D& draw, const Camera3D& camera, float angle)
    {
        if (m_cube == MeshHandle::Invalid)
        {
            m_cube = CreateCube(m_context);
        }

        const auto _view = camera.View();
        draw.m_camera.m_verticalFov = camera.m_verticalFov;
        if (m_glass)
        {
            DrawGlass(draw, _view);
        }
        DrawCube(draw, _view, m_cube, angle, m_material);

        constexpr Color01 _gray{ 0.55f, 0.55f, 0.55f, 1.f };
        static const Vertex3D _floor[]{ { { -5, -1.8f, 2 }, _gray },
                                        { { 5, -1.8f, 2 }, _gray },
                                        { { 5, -1.8f, 12 }, _gray },
                                        { { -5, -1.8f, 12 }, _gray } };
        static constexpr ui4 _indices[]{ 0, 1, 2, 0, 2, 3 };
        draw.Mesh(_floor, _indices, _view);
    }

    void MeshSamples::City(Renderer3D& draw, const Camera3D& camera)
    {
        if (m_cube == MeshHandle::Invalid)
        {
            m_cube = CreateCube(m_context);
        }
        if (m_city == InstanceHandle::Invalid)
        {
            m_city = CreateCity(m_context);
        }

        draw.m_camera.m_far = 90.f;
        draw.m_camera.m_verticalFov = camera.m_verticalFov;
        draw.Instances(m_cube, m_city, camera.View(), m_material);
    }

    void MeshSamples::CycleMaterial()
    {
        switch (m_material.m_shading)
        {
        case ShadingModel::Lit:
            m_material.m_shading = ShadingModel::Unlit;
            break;
        case ShadingModel::Unlit:
            m_material.m_shading = ShadingModel::PBR;
            m_material.m_metallic = 0.8f;
            m_material.m_roughness = 0.35f;
            break;
        case ShadingModel::PBR:
        case ShadingModel::Toon:
            m_material.m_shading = ShadingModel::Lit;
            break;
        }
    }

    void MeshSamples::CycleTexture()
    {
        if (m_checker == TextureHandle::None)
        {
            m_checker = CreateChecker(m_context);
        }

        if (m_material.m_texture == TextureHandle::None)
        {
            m_material.m_texture = m_checker;
            m_material.m_filter = TextureFilter::Nearest;
        }
        else if (m_material.m_filter == TextureFilter::Nearest)
        {
            m_material.m_filter = TextureFilter::Linear;
        }
        else
        {
            m_material.m_texture = TextureHandle::None;
        }
    }
}
