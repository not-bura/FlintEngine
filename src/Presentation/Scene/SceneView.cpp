#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Math.h"
#include "Domain/Std/Memory.h"
#include "Domain/Std/Text.h"

#include "SceneView.h"
#include <algorithm>
#include <cmath>
#include <numbers>
namespace FlintEngine::Presentation
{
    void SceneView::Animate(const Runtime::SceneProgram::Callback& update, sf4 seconds, sf4 delta,
                            FlintStd::span<const ui1> keys)
    {
        if (animated.empty())
        {
            animated = source.Read();
            overrides.resize(animated.size());
        }
        sf4 _inputs[Script::EntityInputs + Script::MaxBindings];
        sf4 _out[Script::EntityOutputs + Script::MaxBindings];
        for (size i = 0; i < animated.size(); ++i)
        {
            const auto& _entity = source.Read()[i];
            const auto& _base = _entity.transform;
            auto& _t = animated[i].transform;
            const sf4 _baseInputs[]{ _base.position.X,
                                     _base.position.Y,
                                     _base.position.Z,
                                     _base.rotation.X,
                                     _base.rotation.Y,
                                     _base.rotation.Z,
                                     _base.scale.X,
                                     _base.scale.Y,
                                     _base.scale.Z,
                                     static_cast<sf4>(i),
                                     static_cast<sf4>(animated.size()),
                                     delta,
                                     _t.position.X,
                                     _t.position.Y,
                                     _t.position.Z,
                                     _t.rotation.X,
                                     _t.rotation.Y,
                                     _t.rotation.Z,
                                     _t.scale.X,
                                     _t.scale.Y,
                                     _t.scale.Z };
            const sf4 _baseOutputs[]{ _t.position.X, _t.position.Y, _t.position.Z, _t.rotation.X, _t.rotation.Y,
                                      _t.rotation.Z, _t.scale.X,    _t.scale.Y,    _t.scale.Z };
            static_assert(FlintStd::size(_baseInputs) == Script::EntityInputs &&
                          FlintStd::size(_baseOutputs) == Script::EntityOutputs);
            FlintStd::copy_n(_baseInputs, Script::EntityInputs, _inputs);
            FlintStd::copy_n(_baseOutputs, Script::EntityOutputs, _out);
            auto& _object = animated[i];
            const auto _offset = i * stride;
            for (size j = 0; j < stride; ++j)
            {
                const auto _index = bindings[_offset + j];
                const auto _value = _index >= 0 ? _object.Values()[_index].value : static_cast<sf4>(_index == -2);
                _inputs[Script::EntityInputs + j] = _out[Script::EntityOutputs + j] = _value;
            }
            Script::Context _context{ FlintStd::span(_inputs).first(Script::EntityInputs + stride),
                                      FlintStd::span(_out).first(Script::EntityOutputs + stride), keys };
            if (named)
            {
                FlintEngine::Array<FlintStd::string_view, 33> _types{ "Transform", _entity.component.View() };
                size _count = 2;
                for (const auto& _type : _entity.Additional())
                {
                    _types.at(_count++) = _type.View();
                }
                fields.clear();
                for (const auto& _field : _object.Values())
                {
                    fields.push_back({ _field.type.View(), _field.key.View(), _field.value });
                }
                _context.entity = _entity.id.View();
                _context.components = FlintStd::span(_types).first(_count);
                _context.fields = fields;
                update(seconds, _context);
            }
            else
            {
                update(seconds, _context);
            }
            auto& _copy = overrides[i];
            const auto _set = [&](size index, sf4 value)
            {
                if (_object.Values()[index].value != value)
                {
                    if (!_copy)
                    {
                        _copy = FlintStd::make_shared<ComponentData>(*_object.extra);
                        _object.extra = _copy;
                    }
                    _copy->values[index].value = value;
                }
            };
            if (named)
            {
                for (size j = 0; j < fields.size(); ++j)
                {
                    _set(j, fields[j].value);
                }
            }
            for (size j = 0; j < stride; ++j)
            {
                const auto _index = bindings[_offset + j];
                if (_index >= 0)
                {
                    _set(static_cast<size>(_index), _out[Script::EntityOutputs + j]);
                }
            }
            _t.position = { _out[0], _out[1], _out[2] };
            _t.rotation = { _out[3], _out[4], _out[5] };
            _t.scale = { _out[6], _out[7], _out[8] };
        }
        transforms.Update(Objects());
    }

    void SceneView::Sync(const Runtime::SceneProgram& program)
    {
        animated.clear();
        overrides.clear();
        named = program.UsesNames();
        stride = program.Bindings().size();
        bindings.clear();
        bindings.reserve(Objects().size() * stride);
        transforms.Update(Objects());
        meshes.clear();
        floors.clear();
        grids.clear();
        terrain.clear();
        for (auto& _list : primitives)
        {
            _list.clear();
        }
        constexpr FlintStd::string_view _kinds[]{ "Torus", "Tetrahedron", "Cylinder" };
        for (size i = 0; i < Objects().size(); ++i)
        {
            const auto& _object = Objects()[i];
            for (const auto& _binding : program.Bindings())
            {
                // -1 is absent, -2 is a present tag. Other values index immutable field layouts.
                si4 _index = -1;
                if (_binding.key == "present")
                {
                    if (_object.Has(_binding.type))
                    {
                        _index = -2;
                    }
                }
                else
                {
                    for (size j = 0; j < _object.Values().size(); ++j)
                    {
                        const auto& _field = _object.Values()[j];
                        if (_field.type == _binding.type && _field.key == _binding.key)
                        {
                            _index = static_cast<si4>(j);
                            break;
                        }
                    }
                }
                bindings.push_back(_index);
            }
            if (_object.Has("Cube") || _object.Has("Mesh Renderer"))
            {
                meshes.push_back(i);
            }
            if (_object.Has("Floor"))
            {
                floors.push_back(i);
            }
            if (_object.Has("Instance Grid"))
            {
                grids.push_back(i);
            }
            if (_object.Has("Terrain"))
            {
                terrain.push_back(i);
            }
            for (size j = 0; j < primitives.size(); ++j)
            {
                if (_object.Has(_kinds[j]))
                {
                    primitives[j].push_back(i);
                }
            }
        }
    }
    static Matrix4x4 Model(float yaw, float tilt, const Vector3& position)
    {
        auto _model = Matrix4x4::RotationX(tilt).MultiplyAffine(Matrix4x4::RotationY(yaw));
        _model.SetTranslation(position.X, position.Y, position.Z);
        return _model;
    }

    Transform SceneView::Pose(size index) const
    {
        auto _pose = Objects()[index].transform;
        if (Objects()[index].depth)
        {
            const auto& _m = transforms.World(index).values;
            _pose.position = { _m[12], _m[13], _m[14] };
            const auto _length = [&](size column) { return FlintStd::hypot(_m[column], _m[column + 1], _m[column + 2]); };
            _pose.scale = { _length(0), _length(4), _length(8) };
            constexpr float _degrees = 180.f / FlintStd::numbers::pi_v<float>;
            _pose.rotation.X = FlintStd::atan2(-_m[9], _m[10]) * _degrees;
            _pose.rotation.Y = FlintStd::atan2(_m[8], FlintStd::hypot(_m[9], _m[10])) * _degrees;
        }
        return _pose;
    }

    Matrix4x4 SceneView::ModelAt(size index, float yaw, float tilt, const Vector3& dimensions) const
    {
        constexpr float _rad = FlintStd::numbers::pi_v<float> / 180;
        const auto& _transform = Objects()[index].transform;
        const auto& _rotation = _transform.rotation;
        const auto& _scale = _transform.scale;
        const auto _size = Matrix4x4::Scale(_scale.X / dimensions.X, _scale.Y / dimensions.Y, _scale.Z / dimensions.Z);
        const auto _model = Model(yaw + _rotation.Y * _rad, tilt + _rotation.X * _rad, _transform.position);
        const auto _local = _model.MultiplyAffine(Matrix4x4::RotationZ(_rotation.Z * _rad)).MultiplyAffine(_size);
        const auto _parent = transforms.Parent(index);
        return _parent == Runtime::WorldTransforms::Root ? _local : transforms.World(_parent).MultiplyAffine(_local);
    }

}
