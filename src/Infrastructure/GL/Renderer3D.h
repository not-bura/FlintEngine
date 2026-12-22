#include "Domain/Type.h"
#pragma once
#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Math.h"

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
        Vector3 position;
        Color01 color;
        float u = 0.f;
        float v = 0.f;
        Vector3 normal{ 0, 0, 0 };
    };

    struct Perspective
    {
        float verticalFov = 1.04719755f;
        float nearPlane = 0.1f;
        float farPlane = 1000.f;
    };

    // NOTE: Light positions and the direction toward the sun use camera space.
    struct PointLight
    {
        Vector3 position{ 0, 0, 0 };
        float radius = 5.f;
        Vector3 color{ 1, 1, 1 };
        float intensity = 1.f;
    };

    struct Lighting
    {
        static constexpr ui4 maxPoints = 8;
        Vector3 sunDirection{ -0.4f, 0.7f, -0.6f };
        float shadowExtent = 16.f;
        Vector3 sunColor{ 1, 1, 1 };
        float sunIntensity = 1.f;
        PointLight points[maxPoints];
        ui4 count = 0;

        bool IsValid() const noexcept
        {
            const auto _finite = [](const Vector3& v)
            { return FlintStd::isfinite(v.X) && FlintStd::isfinite(v.Y) && FlintStd::isfinite(v.Z); };
            const auto _color = [&](const Vector3& v, float intensity)
            { return _finite(v) && v.X >= 0 && v.Y >= 0 && v.Z >= 0 && intensity >= 0 && FlintStd::isfinite(intensity); };
            const auto& _d = sunDirection;
            const float _length = _d.X * _d.X + _d.Y * _d.Y + _d.Z * _d.Z;
            if (count > maxPoints || !FlintStd::isfinite(_length) || _length < 1e-8f ||
                !_color(sunColor, sunIntensity) || !(shadowExtent > 0 && FlintStd::isfinite(shadowExtent)))
            {
                return false;
            }

            for (ui4 i = 0; i < count; ++i)
            {
                const auto& _point = points[i];
                if (!_finite(_point.position) || !_color(_point.color, _point.intensity) ||
                    !(_point.radius > 0 && FlintStd::isfinite(_point.radius)))
                {
                    return false;
                }
            }
            return true;
        }
    };

    struct DrawLayers
    {
        ui4 mask = 1;
        bool castShadows = true;
    };

    struct RendererListFilter
    {
        ui4 opaque = ~ui4(0);
        ui4 transparent = ~ui4(0);
        ui4 shadow = ~ui4(0);
    };

    struct RendererLists
    {
        struct Item
        {
            ::size index;
            ::size dynamic;
            ::size batch;
            float depth;
        };

        FlintEngine::List<::size> sources;
        FlintEngine::List<Item> opaque;
        FlintEngine::List<Item> transparent;
        FlintEngine::List<Item> shadow;

        void Clear() noexcept
        {
            sources.clear();
            opaque.clear();
            transparent.clear();
            shadow.clear();
        }
    };

    class Renderer3D
    {
    private:
        friend class RenderContext;

        struct Draw
        {
            FlintStd::span<const Vertex3D> vertices;
            FlintStd::span<const ui4> indices;
            Matrix4x4 modelView;
            MeshHandle mesh;
            Material material;
            InstanceHandle instances = InstanceHandle::Invalid;
            DrawLayers layers;
        };

        FlintEngine::List<Draw> m_draws;

    public:
        RendererListFilter filter;
        Perspective camera;
        Lighting lighting;
        float studioIntensity = 0.f;

        void Clear() noexcept
        {
            m_draws.clear();
        }

        void BuildLists(RendererLists& lists, bool shadows) const
        {
            lists.Clear();
            ::size _dynamic = 0;
            ::size _batch = 0;
            for (::size i = 0; i < m_draws.size(); ++i)
            {
                const auto& _draw = m_draws[i];
                const bool _alpha = _draw.material.blend == BlendMode::Alpha;
                const ui4 _mask = _draw.layers.mask;
                const bool _visible = (_mask & (_alpha ? filter.transparent : filter.opaque)) != 0;
                const bool _caster = shadows && !_alpha && _draw.layers.castShadows && (_mask & filter.shadow);
                if (!_visible && !_caster)
                {
                    continue;
                }

                const bool _instanced = _draw.instances != InstanceHandle::Invalid;
                const float _depth = _draw.modelView.values[14];
                if (_alpha && (_instanced || !FlintStd::isfinite(_depth)))
                {
                    throw FlintStd::invalid_argument("Transparent draws require individually sortable finite depths");
                }

                // NOTE: Shared slots keep filtered shadow and camera lists aligned with a single upload.
                const RendererLists::Item _item{ lists.sources.size(), _dynamic, _instanced ? _batch : SIZE_MAX, _depth };
                lists.sources.push_back(i);
                _dynamic += _draw.mesh == MeshHandle::Invalid && !_draw.indices.empty();
                _batch += _instanced;
                if (_visible)
                {
                    (_alpha ? lists.transparent : lists.opaque).push_back(_item);
                }
                if (_caster)
                {
                    lists.shadow.push_back(_item);
                }
            }

            FlintStd::sort(lists.transparent.begin(), lists.transparent.end(), [](const auto& a, const auto& b)
            {
                return a.depth == b.depth ? a.index < b.index : a.depth > b.depth;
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
                throw FlintStd::invalid_argument("Invalid instance handle");
            }
            m_draws.push_back({ {}, {}, view, mesh, material, instances, layers });
        }

        // NOTE: Mesh storage must stay valid until Render returns.
        void Mesh(FlintStd::span<const Vertex3D> vertices, FlintStd::span<const ui4> indices, const Matrix4x4& modelView,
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
