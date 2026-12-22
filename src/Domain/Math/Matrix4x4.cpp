#include "Domain/Std/Math.h"

#include "Matrix4x4.h"
#include <cassert>
#include <cmath>
#if defined(_M_X64) || defined(__SSE2__)
#include <emmintrin.h>
#endif

namespace FlintEngine
{
    Matrix4x4 Matrix4x4::RotationX(float radians) noexcept
    {
        const float _c = FlintStd::cos(radians);
        const float _s = FlintStd::sin(radians);
        return { { 1, 0, 0, 0, 0, _c, _s, 0, 0, -_s, _c, 0, 0, 0, 0, 1 } };
    }

    Matrix4x4 Matrix4x4::RotationY(float radians) noexcept
    {
        const float _c = FlintStd::cos(radians);
        const float _s = FlintStd::sin(radians);
        return { { _c, 0, -_s, 0, 0, 1, 0, 0, _s, 0, _c, 0, 0, 0, 0, 1 } };
    }

    Matrix4x4 Matrix4x4::RotationZ(float radians) noexcept
    {
        const float _c = FlintStd::cos(radians);
        const float _s = FlintStd::sin(radians);
        return { { _c, _s, 0, 0, -_s, _c, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 } };
    }

#if defined(_M_X64) || defined(__SSE2__)
    namespace
    {
        template <bool Affine> Matrix4x4 Product(const float* a, const float* b) noexcept
        {
            const auto _x = _mm_loadu_ps(a);
            const auto _y = _mm_loadu_ps(a + 4);
            const auto _z = _mm_loadu_ps(a + 8);
            const auto _w = _mm_loadu_ps(a + 12);
            const auto _column = [&](int offset)
            {
                const auto* _v = b + offset;
                const auto _xy = _mm_add_ps(_mm_mul_ps(_x, _mm_set1_ps(_v[0])), _mm_mul_ps(_y, _mm_set1_ps(_v[1])));
                const auto _xyz = _mm_add_ps(_xy, _mm_mul_ps(_z, _mm_set1_ps(_v[2])));
                if constexpr (Affine)
                {
                    return offset == 12 ? _mm_add_ps(_xyz, _w) : _xyz;
                }
                return _mm_add_ps(_xyz, _mm_mul_ps(_w, _mm_set1_ps(_v[3])));
            };

            Matrix4x4 _result;
            _mm_storeu_ps(_result.values, _column(0));
            _mm_storeu_ps(_result.values + 4, _column(4));
            _mm_storeu_ps(_result.values + 8, _column(8));
            _mm_storeu_ps(_result.values + 12, _column(12));
            return _result;
        }
    }
#endif

    Matrix4x4 Matrix4x4::Multiply(const Matrix4x4& rhs) const noexcept
    {
#if defined(_M_X64) || defined(__SSE2__)
        return Product<false>(values, rhs.values);
#else
        return MultiplyScalar(rhs);
#endif
    }

    Matrix4x4 Matrix4x4::MultiplyAffine(const Matrix4x4& rhs) const noexcept
    {
        assert(IsAffine() && rhs.IsAffine());
#if defined(_M_X64) || defined(__SSE2__)
        return Product<true>(values, rhs.values);
#else
        return MultiplyScalar(rhs);
#endif
    }
}
