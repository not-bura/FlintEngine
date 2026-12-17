#pragma once
#include "Material.h"
#include "Domain/Math/Matrix4x4.h"
#include <algorithm>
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
        Vector3 m_normal{ 0, 0, 0 };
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

    struct DrawLayers
    {
        ui4 m_mask = 1;
        bool m_castShadows = true;
    };

    struct RendererListFilter
    {
        ui4 m_opaque = ~ui4(0);
        ui4 m_transparent = ~ui4(0);
        ui4 m_shadow = ~ui4(0);
    };

    struct RendererLists
    {
        struct Item
        {
            size_t m_index;
            size_t m_dynamic;
            size_t m_batch;
            float m_depth;
        };

        std::vector<size_t> m_sources;
        std::vector<Item> m_opaque;
        std::vector<Item> m_transparent;
        std::vector<Item> m_shadow;

        void Clear() noexcept
        {
            m_sources.clear();
            m_opaque.clear();
            m_transparent.clear();
            m_shadow.clear();
        }
    };

    class Renderer3D
    {
        friend class RenderContext;

        struct Draw
        {
            std::span<const Vertex3D> m_vertices;
            std::span<const ui4> m_indices;
            Matrix4x4 m_modelView;
            MeshHandle m_mesh;
            Material m_material;
            InstanceHandle m_instances = InstanceHandle::Invalid;
            DrawLayers m_layers;
        };

        std::vector<Draw> m_draws;

    public:
        RendererListFilter m_filter;
        Perspective m_camera;
        Lighting m_lighting;
        float m_studioIntensity = 0.f;

        void Clear() noexcept
        {
            m_draws.clear();
        }

        void BuildLists(RendererLists& lists, bool shadows) const
        {
            lists.Clear();
            size_t _dynamic = 0;
            size_t _batch = 0;
            for (size_t i = 0; i < m_draws.size(); ++i)
            {
                const auto& _draw = m_draws[i];
                const bool _alpha = _draw.m_material.m_blend == BlendMode::Alpha;
                const ui4 _mask = _draw.m_layers.m_mask;
                const bool _visible = (_mask & (_alpha ? m_filter.m_transparent : m_filter.m_opaque)) != 0;
                const bool _caster = shadows && !_alpha && _draw.m_layers.m_castShadows && (_mask & m_filter.m_shadow);
                if (!_visible && !_caster)
                {
                    continue;
                }

                const bool _instanced = _draw.m_instances != InstanceHandle::Invalid;
                const float _depth = _draw.m_modelView.m_values[14];
                if (_alpha && (_instanced || !std::isfinite(_depth)))
                {
                    throw std::invalid_argument("Transparent draws require individually sortable finite depths");
                }

                // NOTE: Shared slots keep filtered shadow and camera lists aligned with a single upload.
                const RendererLists::Item _item{ lists.m_sources.size(), _dynamic, _instanced ? _batch : SIZE_MAX, _depth };
                lists.m_sources.push_back(i);
                _dynamic += _draw.m_mesh == MeshHandle::Invalid && !_draw.m_indices.empty();
                _batch += _instanced;
                if (_visible)
                {
                    (_alpha ? lists.m_transparent : lists.m_opaque).push_back(_item);
                }
                if (_caster)
                {
                    lists.m_shadow.push_back(_item);
                }
            }

            std::sort(lists.m_transparent.begin(), lists.m_transparent.end(), [](const auto& a, const auto& b)
            {
                return a.m_depth == b.m_depth ? a.m_index < b.m_index : a.m_depth > b.m_depth;
            });
        }

        void Mesh(MeshHandle mesh, const Matrix4x4& modelView, const Material& material = {}, DrawLayers layers = {})
        {
            m_draws.push_back({ {}, {}, modelView, mesh, material, InstanceHandle::Invalid, layers });
        }

        void Instances(MeshHandle mesh, InstanceHandle instances, const Matrix4x4& view,
                       const Material& material = {}, DrawLayers layers = {})
        {
            if (instances == InstanceHandle::Invalid)
            {
                throw std::invalid_argument("Invalid instance handle");
            }
            m_draws.push_back({ {}, {}, view, mesh, material, instances, layers });
        }

        // NOTE: Mesh storage must stay valid until Render returns.
        void Mesh(std::span<const Vertex3D> vertices, std::span<const ui4> indices, const Matrix4x4& modelView,
                  const Material& material = {}, DrawLayers layers = {})
        {
            if (!indices.empty())
            {
                m_draws.push_back(
                    { vertices, indices, modelView, MeshHandle::Invalid, material, InstanceHandle::Invalid, layers });
            }
        }
    };
}
