#include "Domain/Std/Algorithm.h"
#include "Domain/Collections/Span.hpp"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Math.h"
#include "Domain/Std/Text.h"
#include "Domain/Std/Values.h"

#include "Scene2D.h"
#include <cmath>
#include <algorithm>
#include <numbers>

namespace FlintEngine::Runtime
{
    Scene2D::Scene2D(Span<const SceneObject> objects)
    {
        Update(objects);
    }

    void Scene2D::Update(Span<const SceneObject> objects)
    {
        m_transforms.Update(objects);
        Sync(objects, m_transforms);
    }

    void Scene2D::Sync(Span<const SceneObject> objects, const WorldTransforms& transforms)
    {
        size _count = 0;
        bool _camera = false;
        m_camera = {};
        for (ui4 i = 0; i < objects.size(); ++i)
        {
            const auto& _object = objects[i];
            const auto& _m = transforms.World(i).values;
            if (!_camera && _object.Has("Camera"))
            {
                m_camera =
                    Matrix3x3::Rotation(FlintStd::atan2(_m[1], _m[0])) * Matrix3x3::Translation(-50 * _m[12], 50 * _m[13]);
                _camera = true;
            }

            const auto _append = [&](UTF8StringView kind)
            {
                const auto _shape = ResolveShape(kind);
                if (_shape == Shape::None)
                {
                    return;
                }

                ui4 _slot = _shape == Shape::Circle ? 2 : _shape == Shape::Triangle ? 1 : 0;
                for (const auto& _field : _object.Values())
                {
                    if (_field.type == kind && _field.key == "Palette" && _field.value >= 1 && _field.value <= 256 &&
                        FlintStd::floor(_field.value) == _field.value)
                    {
                        _slot = static_cast<ui4>(_field.value) - 1;
                    }
                }
                if (_count == m_instances.size())
                {
                    m_instances.emplace_back();
                }
                else if (!transforms.Changed(i) && m_instances[_count].owner == i &&
                         m_instances[_count].shape == _shape && m_instances[_count].slot == _slot)
                {
                    ++_count;
                    return;
                }
                // NOTE: World Y points up. Screen Y points down. Each shape spans two local units.
                const Matrix3x3 _model{ { 25 * _m[0], -25 * _m[1], 0, -25 * _m[4], 25 * _m[5], 0, 50 * _m[12],
                                          -50 * _m[13], 1 } };
                m_instances[_count++] = { i, _shape, _slot, _model };
            };
            _append(_object.component.View());
            for (const auto& type : _object.Additional())
            {
                _append(type.View());
            }
        }
        m_instances.resize(_count);
    }

    Matrix3x3 Scene2D::View(si4 width, si4 height) const
    {
        const float _fit = (FlintStd::min)(width / 960.f, height / 540.f);
        return Matrix3x3::Translation(width * 0.5f, height * 0.5f) * Matrix3x3::Scale(_fit, _fit) * m_camera;
    }

    FlintStd::optional<size> Scene2D::Pick(si4 x, si4 y, si4 width, si4 height) const
    {
        if (width <= 0 || height <= 0 || x < 0 || y < 0 || x >= width || y >= height)
        {
            return {};
        }
        const auto _view = View(width, height);
        for (auto it = m_instances.rbegin(); it != m_instances.rend(); ++it)
        {
            // NOTE: Invert the exact affine transform used for drawing, including mirrored axes.
            const auto _matrix = _view * it->model;
            const auto& _m = _matrix.values;
            const auto _det = _m[0] * _m[4] - _m[3] * _m[1];
            if (_det == 0)
            {
                continue;
            }
            const auto _dx = static_cast<float>(x) - _m[6];
            const auto _dy = static_cast<float>(y) - _m[7];
            const auto _u = (_dx * _m[4] - _dy * _m[3]) / _det;
            const auto _v = (_dy * _m[0] - _dx * _m[1]) / _det;
            if (!(FlintStd::abs(_u) <= 1 && FlintStd::abs(_v) <= 1))
            {
                continue;
            }
            if (it->shape == Shape::Circle && _u * _u + _v * _v > 1)
            {
                continue;
            }
            if (it->shape == Shape::Triangle && 2 * FlintStd::abs(_u) > 1 + _v)
            {
                continue;
            }
            return it->owner;
        }
        return {};
    }
}
