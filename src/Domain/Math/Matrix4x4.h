#pragma once

#include "Domain/Std/Core.h"

#include "Vector3.h"
#include <type_traits>

namespace FlintEngine
{
    // NOTE: Column vectors, matching GLSL mat4. Keep 4-byte alignment for packed push constants.
    struct Matrix4x4
    {
        float values[16] =
        {
            1, 0, 0, 0,
            0, 1, 0, 0,
            0, 0, 1, 0,
            0, 0, 0, 1
        };

        constexpr bool IsAffine() const noexcept
        {
            return values[3] == 0 && values[7] == 0 && values[11] == 0 && values[15] == 1;
        }

        constexpr void SetTranslation(float x, float y, float z) noexcept
        {
            values[12] = x;
            values[13] = y;
            values[14] = z;
        }

        static constexpr Matrix4x4 Translation(float x, float y, float z) noexcept
        {
            Matrix4x4 _result;
            _result.SetTranslation(x, y, z);
            return _result;
        }

        static constexpr Matrix4x4 Scale(float x, float y, float z) noexcept
        {
            Matrix4x4 _result;
            _result.values[0] = x;
            _result.values[5] = y;
            _result.values[10] = z;
            return _result;
        }

        static Matrix4x4 RotationX(float radians) noexcept;
        static Matrix4x4 RotationY(float radians) noexcept;
        static Matrix4x4 RotationZ(float radians) noexcept;

        constexpr Matrix4x4 operator * (const Matrix4x4& rhs) const noexcept
        {
            if (!FlintStd::is_constant_evaluated())
            {
                return Multiply(rhs);
            }
            return MultiplyScalar(rhs);
        }

        // NOTE: Both operands must have a final row of (0, 0, 0, 1).
        Matrix4x4 MultiplyAffine(const Matrix4x4& rhs) const noexcept;

        Vector3 TransformDirection(const Vector3& v) const noexcept
        {
            return
            {
                values[0] * v.X + values[4] * v.Y + values[8] * v.Z,
                values[1] * v.X + values[5] * v.Y + values[9] * v.Z,
                values[2] * v.X + values[6] * v.Y + values[10] * v.Z
            };
        }

        Vector3 TransformPoint(const Vector3& p) const noexcept
        {
            return
            {
                values[0] * p.X + values[4] * p.Y + values[8] * p.Z + values[12],
                values[1] * p.X + values[5] * p.Y + values[9] * p.Z + values[13],
                values[2] * p.X + values[6] * p.Y + values[10] * p.Z + values[14]
            };
        }

    private:
        Matrix4x4 Multiply(const Matrix4x4& rhs) const noexcept;

        constexpr Matrix4x4 MultiplyScalar(const Matrix4x4& rhs) const noexcept
        {
            Matrix4x4 _result;
            const auto& _b = rhs.values;
            for (int i = 0; i < 16; i += 4)
            {
                for (int j = 0; j < 4; ++j)
                {
                    _result.values[i + j]
                        = values[j]         * _b[i]
                        + values[j + 4]     * _b[i + 1]
                        + values[j + 8]     * _b[i + 2]
                        + values[j + 12]    * _b[i + 3];
                }
            }
            return _result;
        }
    };

    static_assert(sizeof(Matrix4x4) == 64 && alignof(Matrix4x4) == alignof(float));
    static_assert(FlintStd::is_trivially_copyable_v<Matrix4x4> && FlintStd::is_standard_layout_v<Matrix4x4>);
}
