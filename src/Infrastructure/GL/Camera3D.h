#pragma once

#include "Renderer3D.h"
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
        ModelView View() const noexcept
        {
            const float _c = std::cos(m_yaw);
            const float _s = std::sin(m_yaw);
            const float _u = std::cos(m_pitch);
            const float _v = std::sin(m_pitch);
            const float _z = _s * m_x + _c * m_z;
            const ModelView _view{ { _c, _s * _v, _s * _u, 0, 0, _u, -_v, 0, -_s, _c * _v, _c * _u, 0,
                                     _s * m_z - _c * m_x, -_u * m_y - _v * _z, _v * m_y - _u * _z, 1 } };
            return _view;
        }

        ModelView Apply(const ModelView& model) const noexcept
        {
            const auto _view = View();
            const auto& _v = _view.m_values;
            const auto& _m = model.m_values;
            ModelView _result;
            for (int i = 0; i < 16; i += 4)
            {
                for (int j = 0; j < 4; ++j)
                {
                    _result.m_values[i + j] =
                        _v[j] * _m[i] + _v[j + 4] * _m[i + 1] + _v[j + 8] * _m[i + 2] + _v[j + 12] * _m[i + 3];
                }
            }
            return _result;
        }

        void Move(float right, float up, float forward) noexcept
        {
            const auto _view = View();
            const auto& _v = _view.m_values;
            m_x += right * _v[0] + forward * _v[2];
            m_y += up + forward * _v[6];
            m_z += right * _v[8] + forward * _v[10];
        }
    };
}
