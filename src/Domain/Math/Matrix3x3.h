#pragma once

#include "Point2D.h"
#include <cmath>

namespace FlintEngine
{
    // NOTE: Column-major homogeneous coordinates. The rightmost transform runs first.
    struct Matrix3x3
    {
        float m_values[9] =
        {
            1, 0, 0,
            0, 1, 0,
            0, 0, 1
        };

        constexpr bool IsAffine() const noexcept
        {
            return m_values[2] == 0 && m_values[5] == 0 && m_values[8] == 1;
        }

        static constexpr Matrix3x3 Translation(float x, float y) noexcept
        {
            return { { 1, 0, 0, 0, 1, 0, x, y, 1 } };
        }

        static constexpr Matrix3x3 Scale(float x, float y) noexcept
        {
            return { { x, 0, 0, 0, y, 0, 0, 0, 1 } };
        }

        static Matrix3x3 Rotation(float radians) noexcept
        {
            const float _c = std::cos(radians);
            const float _s = std::sin(radians);
            return { { _c, _s, 0, -_s, _c, 0, 0, 0, 1 } };
        }

        constexpr Matrix3x3 operator*(const Matrix3x3& rhs) const noexcept
        {
            Matrix3x3 _result;
            const auto& _b = rhs.m_values;
            for (int i = 0; i < 9; i += 3)
            {
                for (int j = 0; j < 3; ++j)
                {
                    _result.m_values[i + j] = m_values[j] * _b[i] + m_values[j + 3] * _b[i + 1] +
                                              m_values[j + 6] * _b[i + 2];
                }
            }
            return _result;
        }

        constexpr Point2D TransformPoint(Point2D p) const noexcept
        {
            return
            {
                m_values[0] * p.m_x + m_values[3] * p.m_y + m_values[6],
                m_values[1] * p.m_x + m_values[4] * p.m_y + m_values[7]
            };
        }

        constexpr Point2D TransformDirection(Point2D v) const noexcept
        {
            return
            {
                m_values[0] * v.m_x + m_values[3] * v.m_y,
                m_values[1] * v.m_x + m_values[4] * v.m_y
            };
        }
    };
}
