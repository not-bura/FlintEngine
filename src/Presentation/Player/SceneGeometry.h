#pragma once
#include "Domain/Std/Containers.h"

#include "Application/Scene/SceneProgram.h"
#include "Domain/Math/Matrix4x4.h"

namespace FlintEngine::Presentation
{
    inline FlintEngine::List<Matrix4x4> GridModels(const Runtime::SceneProgram& program)
    {
        const auto _radius = static_cast<si4>(program.Count("GridRadius", 1, 256));
        const auto _spacing = program.Value("GridSpacing", 1);
        const auto _width = program.Value("HalfWidth", 0.5f);
        const auto _ground = program.Value("Ground");
        const auto _sample = program.BindContext("InstanceHeight");
        FlintEngine::List<Matrix4x4> _models;
        for (si4 z = -_radius; z <= _radius; ++z)
        {
            for (si4 x = -_radius; x <= _radius; ++x)
            {
                const sf4 _inputs[]{ static_cast<sf4>(z) };
                const auto _height = _sample ? _sample(static_cast<sf4>(x), { _inputs }) : 1.f;
                auto& _model = _models.emplace_back(Matrix4x4::Scale(_width, _height, _width));
                _model.SetTranslation(_spacing * x, _height + _ground, _spacing * z);
            }
        }
        return _models;
    }

    inline FlintEngine::List<Vector3> TerrainPoints(const Runtime::SceneProgram& program)
    {
        const auto _height = program.BindContext("Height");
        constexpr si4 SIDE = 129;
        FlintEngine::List<Vector3> _vertices;
        FlintEngine::List<Vector3> _points;
        for (si4 z = 0; z < SIDE; ++z)
        {
            for (si4 x = 0; x < SIDE; ++x)
            {
                const sf4 _wx = (x - SIDE / 2) * 0.5f;
                const sf4 _wz = (z - SIDE / 2) * 0.5f;
                const sf4 _inputs[]{ _wz };
                _vertices.emplace_back(_wx, _height ? _height(_wx, { _inputs }) : 0.f, _wz);
                if (x && z)
                {
                    const auto _i = z * SIDE + x;
                    for (auto offset : { 0, 1, SIDE, 1, SIDE + 1, SIDE })
                    {
                        _points.push_back(_vertices[_i - offset]);
                    }
                }
            }
        }
        return _points;
    }
}
