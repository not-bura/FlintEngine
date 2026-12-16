#pragma once
#include "Material.h"
#include "Domain/Math/Vector3.h"
#include <span>
#include <stdexcept>
#include <cmath>
#include <vector>

namespace FlintEngine
{
    enum class MeshHandle : ui8
    {
        Invalid = 0
    };

    enum class InstanceHandle : ui8
    {
        Invalid = 0
    };

    struct Vertex3D
    {
        Vector3 m_position;
        Color01 m_color;
        float m_u = 0.f;
        float m_v = 0.f;
    };

    // NOTE: Column-major affine transform from object space to camera space.
    struct ModelView
    {
        float m_values[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
    };

    struct Perspective
    {
        float m_verticalFov = 1.04719755f;
        float m_near = 0.1f;
        float m_far = 1000.f;
    };

    // NOTE: Light positions and the direction toward the sun use camera space.
    struct PointLight
    {
        Vector3 m_position{ 0, 0, 0 };
        float m_radius = 5.f;
        Vector3 m_color{ 1, 1, 1 };
        float m_intensity = 1.f;
    };

    struct Lighting
    {
        static constexpr ui4 maxPoints = 8;
        Vector3 m_sunDirection{ -0.4f, 0.7f, -0.6f };
        float m_shadowExtent = 16.f;
        Vector3 m_sunColor{ 1, 1, 1 };
        float m_sunIntensity = 1.f;
        PointLight m_points[maxPoints];
        ui4 m_count = 0;

        bool IsValid() const noexcept
        {
            const auto _finite = [](const Vector3& v)
            { return std::isfinite(v.X) && std::isfinite(v.Y) && std::isfinite(v.Z); };
            const auto _color = [&](const Vector3& v, float intensity)
            { return _finite(v) && v.X >= 0 && v.Y >= 0 && v.Z >= 0 && intensity >= 0 && std::isfinite(intensity); };
            const auto& _d = m_sunDirection;
            const float _length = _d.X * _d.X + _d.Y * _d.Y + _d.Z * _d.Z;
            if (m_count > maxPoints || !std::isfinite(_length) || _length < 1e-8f ||
                !_color(m_sunColor, m_sunIntensity) || !(m_shadowExtent > 0 && std::isfinite(m_shadowExtent)))
            {
                return false;
            }

            for (ui4 i = 0; i < m_count; ++i)
            {
                const auto& _point = m_points[i];
                if (!_finite(_point.m_position) || !_color(_point.m_color, _point.m_intensity) ||
                    !(_point.m_radius > 0 && std::isfinite(_point.m_radius)))
                {
                    return false;
                }
            }
            return true;
        }
    };

    class Renderer3D
    {
        friend class RenderContext;

        struct Draw
        {
            std::span<const Vertex3D> m_vertices;
            std::span<const ui4> m_indices;
            ModelView m_modelView;
            MeshHandle m_mesh;
            Material m_material;
            InstanceHandle m_instances = InstanceHandle::Invalid;
        };

        std::vector<Draw> m_draws;

    public:
        Perspective m_camera;
        Lighting m_lighting;

        void Clear() noexcept
        {
            m_draws.clear();
        }

        void Mesh(MeshHandle mesh, const ModelView& modelView, const Material& material = {})
        {
            m_draws.push_back({ {}, {}, modelView, mesh, material });
        }

        void Instances(MeshHandle mesh, InstanceHandle instances, const ModelView& view, const Material& material = {})
        {
            if (instances == InstanceHandle::Invalid)
            {
                throw std::invalid_argument("Invalid instance handle");
            }
            m_draws.push_back({ {}, {}, view, mesh, material, instances });
        }

        // NOTE: Mesh storage must stay valid until Render returns.
        void Mesh(std::span<const Vertex3D> vertices, std::span<const ui4> indices, const ModelView& modelView,
                  const Material& material = {})
        {
            if (!indices.empty())
            {
                m_draws.push_back({ vertices, indices, modelView, MeshHandle::Invalid, material });
            }
        }
    };
}
