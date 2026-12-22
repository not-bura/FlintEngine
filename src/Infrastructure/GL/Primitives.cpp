#include "Domain/Std/Errors.h"
#include "Domain/Std/Math.h"

#include "Primitives.h"
#include <numbers>

namespace FlintEngine
{
    namespace
    {
        constexpr float tau = 2.f * FlintStd::numbers::pi_v<float>;
        constexpr Color01 white{ 1.f, 1.f, 1.f, 1.f };

        void CheckSegments(ui4 count)
        {
            if (count < 3 || count > 1024)
            {
                throw FlintStd::invalid_argument("Expected 3 to 1024 segments");
            }
        }

        float Angle(ui4 index, ui4 count)
        {
            // NOTE: Duplicate the UV seam with bit-identical positions.
            return index == count ? 0.f : tau * float(index) / float(count);
        }
    }

    MeshData MakeTorus(ui4 rings, ui4 sides)
    {
        CheckSegments(rings);
        CheckSegments(sides);
        MeshData _mesh;
        _mesh.vertices.reserve((rings + 1) * (sides + 1));
        _mesh.indices.reserve(rings * sides * 6);
        for (ui4 i = 0; i <= rings; ++i)
        {
            const float _a = Angle(i, rings);
            const float _x = FlintStd::cos(_a);
            const float _z = FlintStd::sin(_a);
            for (ui4 j = 0; j <= sides; ++j)
            {
                const float _b = Angle(j, sides);
                const Vector3 _n{ _x * FlintStd::cos(_b), FlintStd::sin(_b), _z * FlintStd::cos(_b) };
                const Vector3 _p = Vector3{ _x, 0, _z } + _n * 0.38f;
                _mesh.vertices.push_back({ _p, white, float(i) / rings, float(j) / sides, _n });
                if (i < rings && j < sides)
                {
                    const ui4 _k = i * (sides + 1) + j;
                    const ui4 _next = _k + sides + 1;
                    _mesh.indices.insert(_mesh.indices.end(),
                                           { _k, _k + 1, _next, _next, _k + 1, _next + 1 });
                }
            }
        }
        return _mesh;
    }

    MeshData MakeCylinder(ui4 sides)
    {
        CheckSegments(sides);
        MeshData _mesh;
        auto& _v = _mesh.vertices;
        auto& _idx = _mesh.indices;
        _v.reserve(2 + 4 * (sides + 1));
        _idx.reserve(12 * sides);
        const Vector3 _up{ 0, 1, 0 };
        const Vector3 _down{ 0, -1, 0 };
        _v.push_back({ _up, white, 0.5f, 0.5f, _up });
        _v.push_back({ _down, white, 0.5f, 0.5f, _down });

        // NOTE: Caps and sides share positions but have different normals and UVs.
        for (ui4 i = 0; i <= sides; ++i)
        {
            const float _a = Angle(i, sides);
            const Vector3 _n{ FlintStd::cos(_a), 0, FlintStd::sin(_a) };
            const float _u = 0.5f + 0.5f * _n.X;
            const float _vCoord = 0.5f + 0.5f * _n.Z;
            _v.push_back({ _n + _up, white, float(i) / sides, 0, _n });
            _v.push_back({ _n + _down, white, float(i) / sides, 1, _n });
            _v.push_back({ _n + _up, white, _u, _vCoord, _up });
            _v.push_back({ _n + _down, white, _u, 1.f - _vCoord, _down });
            if (i < sides)
            {
                const ui4 _k = 2 + i * 4;
                _idx.insert(_idx.end(), { _k, _k + 4, _k + 1, _k + 1, _k + 4, _k + 5 });
                _idx.insert(_idx.end(), { 0, _k + 6, _k + 2, 1, _k + 3, _k + 7 });
            }
        }
        return _mesh;
    }

    MeshData MakeTetrahedron()
    {
        MeshData _mesh;
        const Vector3 _tip{ 0, 1.3f, 0 };
        const Vector3 _a{ 0, -0.9f, -1.35f };
        const Vector3 _b{ 1.1691343f, -0.9f, 0.675f };
        const Vector3 _c{ -1.1691343f, -0.9f, 0.675f };
        const auto _face = [&](Vector3 a, Vector3 b, Vector3 c)
        {
            const auto _k = ui4(_mesh.vertices.size());
            _mesh.vertices.push_back({ a, white, 0, 1 });
            _mesh.vertices.push_back({ b, white, 1, 1 });
            _mesh.vertices.push_back({ c, white, 0.5f, 0 });
            _mesh.indices.insert(_mesh.indices.end(), { _k, _k + 1, _k + 2 });
        };
        _face(_a, _b, _c);
        _face(_b, _a, _tip);
        _face(_c, _b, _tip);
        _face(_a, _c, _tip);
        return _mesh;
    }
}
