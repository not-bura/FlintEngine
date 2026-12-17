#pragma once

#include "Domain/Math/Matrix4x4.h"
#include <cmath>

namespace FlintEngine
{
    struct Camera3D
    {
        float m_x = 0;
        float m_y = 0;
        float m_z = 0;
        float m_yaw = 0;
        float m_pitch = 0;
        float m_verticalFov = 1.04719755f;

        // NOTE: Positive yaw turns right and positive pitch looks down.
        Matrix4x4 View() const noexcept
        {
            const float _c = std::cos(m_yaw);
            const float _s = std::sin(m_yaw);
            const float _u = std::cos(m_pitch);
            const float _v = std::sin(m_pitch);
            const float _z = _s * m_x + _c * m_z;
            const Matrix4x4 _view
            {
                {
                    _c, _s * _v, _s * _u, 0, 0, _u, -_v, 0, -_s, _c * _v, _c * _u, 0,
                    _s * m_z - _c * m_x, -_u * m_y - _v * _z, _v * m_y - _u * _z, 1
                }
            };
            return _view;
        }

        Matrix4x4 Apply(const Matrix4x4& model) const noexcept
        {
            const auto _view = View();
            return model.IsAffine() ? _view.MultiplyAffine(model) : _view * model;
        }

        void Move(float right, float up, float forward) noexcept
        {
            const float _c = std::cos(m_yaw);
            const float _s = std::sin(m_yaw);
            const float _horizontal = forward * std::cos(m_pitch);
            m_x += right * _c + _horizontal * _s;
            m_y += up - forward * std::sin(m_pitch);
            m_z += -right * _s + _horizontal * _c;
        }
    };
}
