#include "MeshSamples.h"
#include <numbers>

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

    Transform SceneView::Pose(size index) const
    {
        auto _pose = Objects()[index].transform;
        if (Objects()[index].depth)
        {
            const auto& _m = transforms.World(index).values;
            _pose.position = { _m[12], _m[13], _m[14] };
            const auto _length = [&](size column)
            {
                return std::hypot(_m[column], _m[column + 1], _m[column + 2]);
            };
            _pose.scale = { _length(0), _length(4), _length(8) };
            constexpr float _degrees = 180.f / std::numbers::pi_v<float>;
            _pose.rotation.X = std::atan2(-_m[9], _m[10]) * _degrees;
            _pose.rotation.Y = std::atan2(_m[8], std::hypot(_m[9], _m[10])) * _degrees;
        }
        return _pose;
    }

    Matrix4x4 SceneView::ModelAt(size index, float yaw, float tilt, const Vector3& dimensions) const
    {
        constexpr float _rad = std::numbers::pi_v<float> / 180;
        const auto& transform = Objects()[index].transform;
        const auto& _rotation = transform.rotation;
        const auto& _scale = transform.scale;
        const auto _size = Matrix4x4::Scale(_scale.X / dimensions.X, _scale.Y / dimensions.Y, _scale.Z / dimensions.Z);
        const auto _model = Model(yaw + _rotation.Y * _rad, tilt + _rotation.X * _rad, transform.position);
        const auto _local = _model.MultiplyAffine(Matrix4x4::RotationZ(_rotation.Z * _rad)).MultiplyAffine(_size);
        const auto _parent = transforms.Parent(index);
        return _parent == Runtime::WorldTransforms::Root ? _local : transforms.World(_parent).MultiplyAffine(_local);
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
            _material.tint = color;
            _material.shading = ShadingModel::Unlit;
            _material.blend = BlendMode::Alpha;
            draw.Mesh(_vertices, _indices, view.MultiplyAffine(_model), _material);
        };

        // NOTE: Submit the near pane first to exercise sorting and opaque depth rejection.
        _pane(0.75f, 3.5f, { 0.1f, 0.8f, 1.f, 0.45f });
        _pane(1.9f, 6.5f, { 1.f, 0.2f, 0.6f, 0.55f });
    }

    void MeshSamples::Preview(Renderer3D& draw, const Camera3D& camera, float angle,
                              const SceneView* scene)
    {
        if (m_cube == MeshHandle::Invalid)
        {
            m_cube = CreateCube(m_context);
        }

        const auto _view = camera.View();
        draw.camera.verticalFov = camera.verticalFov;
        if (m_glass)
        {
            DrawGlass(draw, _view);
        }
        const float _tilt = 0.4f * std::sin(angle * 0.5f);
        if (!scene || scene->Objects().empty())
        {
            draw.Mesh(m_cube, _view.MultiplyAffine(Model(angle, _tilt, { 0, 0, 5 })), m_material);
        }
        for (size i = 0; scene && i < scene->Objects().size(); ++i)
        {
            if (scene->Objects()[i].Has("Cube") || scene->Objects()[i].Has("Mesh Renderer"))
            {
                const auto _model = scene->ModelAt(i, angle, _tilt, { 2, 2, 2 });
                draw.Mesh(m_cube, _view.MultiplyAffine(_model), m_material);
            }
        }

        constexpr Color01 _gray{ 0.55f, 0.55f, 0.55f, 1.f };
        static const Vertex3D _floor[]{ { { -5, -1.8f, 2 }, _gray },
                                        { { 5, -1.8f, 2 }, _gray },
                                        { { 5, -1.8f, 12 }, _gray },
                                        { { -5, -1.8f, 12 }, _gray } };
        static constexpr ui4 _indices[]{ 0, 1, 2, 0, 2, 3 };
        if (!scene || scene->Objects().empty())
        {
            draw.Mesh(_floor, _indices, _view);
        }
        for (size i = 0; scene && i < scene->Objects().size(); ++i)
        {
            if (scene->Objects()[i].Has("Floor"))
            {
                const auto _model = scene->ModelAt(i, 0, 0, { 10, 0.2f, 10 });
                auto _offset = Matrix4x4::Scale(1, 1, 1);
                _offset.SetTranslation(0, 1.8f, -7);
                draw.Mesh(_floor, _indices, _view.MultiplyAffine(_model).MultiplyAffine(_offset));
            }
        }
    }

    void MeshSamples::City(Renderer3D& draw, const Camera3D& camera, const SceneView* scene)
    {
        if (m_cube == MeshHandle::Invalid)
        {
            m_cube = CreateCube(m_context);
        }
        if (m_city == InstanceHandle::Invalid)
        {
            m_city = CreateCity(m_context);
        }

        draw.camera.farPlane = 90.f;
        draw.camera.verticalFov = camera.verticalFov;
        if (!scene || scene->Objects().empty())
        {
            draw.Instances(m_cube, m_city, camera.View(), m_material);
        }
        for (size i = 0; scene && i < scene->Objects().size(); ++i)
        {
            if (scene->Objects()[i].Has("City"))
            {
                const auto _model = scene->ModelAt(i, 0, 0, { 19.2f, 10.8f, 1 });
                draw.Instances(m_cube, m_city, camera.View().MultiplyAffine(_model), m_material);
            }
        }
    }

    void MeshSamples::CycleMaterial()
    {
        switch (m_material.shading)
        {
        case ShadingModel::Lit:
            m_material.shading = ShadingModel::Unlit;
            break;
        case ShadingModel::Unlit:
            m_material.shading = ShadingModel::PBR;
            m_material.metallic = 0.8f;
            m_material.roughness = 0.35f;
            break;
        case ShadingModel::PBR:
        case ShadingModel::Toon:
            m_material.shading = ShadingModel::Lit;
            break;
        }
    }

    void MeshSamples::CycleTexture()
    {
        if (m_checker == TextureHandle::None)
        {
            m_checker = CreateChecker(m_context);
        }

        if (m_material.texture == TextureHandle::None)
        {
            m_material.texture = m_checker;
            m_material.filter = TextureFilter::Nearest;
        }
        else if (m_material.filter == TextureFilter::Nearest)
        {
            m_material.filter = TextureFilter::Linear;
        }
        else
        {
            m_material.texture = TextureHandle::None;
        }
    }
}
