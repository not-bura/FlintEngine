#pragma once

#include "Vector3.h"
#include <type_traits>

namespace FlintEngine
{
    // NOTE: Column vectors, matching GLSL mat4. Keep 4-byte alignment for packed push constants.
    struct Matrix4x4
    {
        float m_values[16] =
        {
            1, 0, 0, 0,
            0, 1, 0, 0,
            0, 0, 1, 0,
            0, 0, 0, 1
        };

        constexpr bool IsAffine() const noexcept
        {
            return m_values[3] == 0 && m_values[7] == 0 && m_values[11] == 0 && m_values[15] == 1;
        }

        constexpr void SetTranslation(float x, float y, float z) noexcept
        {
            m_values[12] = x;
            m_values[13] = y;
            m_values[14] = z;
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
            _result.m_values[0] = x;
            _result.m_values[5] = y;
            _result.m_values[10] = z;
            return _result;
        }

        static Matrix4x4 RotationX(float radians) noexcept;
        static Matrix4x4 RotationY(float radians) noexcept;
        static Matrix4x4 RotationZ(float radians) noexcept;

        constexpr Matrix4x4 operator*(const Matrix4x4& rhs) const noexcept
        {
            if (!std::is_constant_evaluated())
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
                m_values[0] * v.X + m_values[4] * v.Y + m_values[8] * v.Z,
                m_values[1] * v.X + m_values[5] * v.Y + m_values[9] * v.Z,
                m_values[2] * v.X + m_values[6] * v.Y + m_values[10] * v.Z
            };
        }

        Vector3 TransformPoint(const Vector3& p) const noexcept
        {
            return
            {
                m_values[0] * p.X + m_values[4] * p.Y + m_values[8] * p.Z + m_values[12],
                m_values[1] * p.X + m_values[5] * p.Y + m_values[9] * p.Z + m_values[13],
                m_values[2] * p.X + m_values[6] * p.Y + m_values[10] * p.Z + m_values[14]
            };
        }

    private:
        Matrix4x4 Multiply(const Matrix4x4& rhs) const noexcept;

        constexpr Matrix4x4 MultiplyScalar(const Matrix4x4& rhs) const noexcept
        {
            Matrix4x4 _result;
            const auto& _b = rhs.m_values;
            for (int i = 0; i < 16; i += 4)
            {
                for (int j = 0; j < 4; ++j)
                {
                    _result.m_values[i + j] = m_values[j] * _b[i] + m_values[j + 4] * _b[i + 1] +
                                              m_values[j + 8] * _b[i + 2] + m_values[j + 12] * _b[i + 3];
                }
            }
            return _result;
        }
    };

    static_assert(sizeof(Matrix4x4) == 64 && alignof(Matrix4x4) == alignof(float));
    static_assert(std::is_trivially_copyable_v<Matrix4x4> && std::is_standard_layout_v<Matrix4x4>);
}
