#pragma once

#include "Domain/Std/Math.h"

#include "Domain/Math/Matrix4x4.h"
#include <cmath>

namespace FlintEngine
{
    struct Camera3D
    {
        float x = 0;
        float y = 0;
        float z = 0;
        float yaw = 0;
        float pitch = 0;
        float verticalFov = 1.04719755f;

        // NOTE: Positive yaw turns right and positive pitch looks down.
        Matrix4x4 View() const noexcept
        {
            const float _c = FlintStd::cos(yaw);
            const float _s = FlintStd::sin(yaw);
            const float _u = FlintStd::cos(pitch);
            const float _v = FlintStd::sin(pitch);
            const float _z = _s * x + _c * z;
            const Matrix4x4 _view
            {
                {
                    _c, _s * _v, _s * _u, 0, 0, _u, -_v, 0, -_s, _c * _v, _c * _u, 0,
                    _s * z - _c * x, -_u * y - _v * _z, _v * y - _u * _z, 1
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
            const float _c = FlintStd::cos(yaw);
            const float _s = FlintStd::sin(yaw);
            const float _horizontal = forward * FlintStd::cos(pitch);
            x += right * _c + _horizontal * _s;
            y += up - forward * FlintStd::sin(pitch);
            z += -right * _s + _horizontal * _c;
        }
    };
}
