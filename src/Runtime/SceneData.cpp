#include "SceneData.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <set>
#include <sstream>
#include <stdexcept>

namespace FlintEngine::Runtime
{
    bool SceneData::ValidName(const UTF8Text& name)
    {
        return name.View().size() <= 128 && name.View().find_first_not_of(' ') != std::string_view::npos &&
               std::ranges::none_of(name.View(), [](unsigned char c) { return c < 32; });
    }

    std::vector<SceneObject> SceneData::Defaults()
    {
        return
        {
            { UTF8Text("camera"), UTF8Text("Main Camera"), UTF8Text("Camera"), { { 0, 1, -10 } } },
            { UTF8Text("light"), UTF8Text("Directional Light"), UTF8Text("Light"), { { 0, 3, 0 }, { 50, -30, 0 } } },
            { UTF8Text("cube"), UTF8Text("Cube"), UTF8Text("Mesh Renderer"), {} }
        };
    }

    SceneData SceneData::Read(const UTF8Text& data)
    {
        SceneData _scene;
        std::istringstream _in{ std::string(data.View()) };
        _in.imbue(std::locale::classic());
        std::string _tag;
        si4 _version{};
        if (!(_in >> _tag >> _version >> _scene.active >> _scene.selected) || _tag != "FlintProject" ||
            (_version < 1 || _version > 4))
        {
            throw std::runtime_error("Invalid or unsupported Flint project");
        }
        if (_version >= 2)
        {
            size _count;
            if (!(_in >> _count) || _count > 4096 || !_scene.active)
            {
                throw std::runtime_error("Invalid object count");
            }
            _scene.objects.resize(_count);
        }
        else
        {
            _scene.objects = Defaults();
        }
        if (_scene.selected >= std::max<size>(1, _scene.objects.size()))
        {
            throw std::runtime_error("Invalid selection");
        }
        std::set<EntityId> _ids;
        ui4 _maxDepth = 0;
        for (auto& object : _scene.objects)
        {
            if (_version >= 2)
            {
                std::string _name, _component;
                if (!(_in >> _tag >> std::quoted(_name) >> std::quoted(_component) >> object.depth) ||
                    object.depth > _maxDepth || _tag.size() > 64 || _component.size() > 128)
                {
                    throw std::runtime_error("Invalid scene object");
                }
                _maxDepth = std::min(64u, object.depth + 1);
                object.id = UTF8Text(_tag);
                object.name = UTF8Text(_name);
                object.component = UTF8Text(_component);
                if (!ValidName(object.id.value) || !_ids.insert(object.id).second ||
                    !ValidName(object.name) || !ValidName(object.component))
                {
                    throw std::runtime_error("Invalid scene metadata");
                }
            }
            else if (!(_in >> _tag) || _tag != object.id)
            {
                throw std::runtime_error("Invalid scene object");
            }
            if (_version >= 3)
            {
                ui4 _count{};
                if (!(_in >> _count) || _count > 31)
                {
                    throw std::runtime_error("Invalid component count");
                }
                std::vector<UTF8Text> _types;
                _types.reserve(_count);
                for (ui4 i = 0; i < _count; ++i)
                {
                    std::string _type;
                    if (!(_in >> std::quoted(_type)) || object.Has(_type) ||
                        std::ranges::find(_types, UTF8Text(_type)) != _types.end())
                    {
                        throw std::runtime_error("Missing or duplicate component");
                    }
                    _types.emplace_back(std::move(_type));
                    if (!ValidName(_types.back()))
                    {
                        throw std::runtime_error("Invalid component");
                    }
                }
                ComponentData _data{ std::move(_types) };
                if (_version == 4)
                {
                    ui4 _fields{};
                    if (!(_in >> _fields) || _fields > 256)
                    {
                        throw std::runtime_error("Invalid property count");
                    }
                    for (ui4 i = 0; i < _fields; ++i)
                    {
                        std::string _owner, _key;
                        sf4 _value{};
                        if (!(_in >> std::quoted(_owner) >> std::quoted(_key) >> _value) ||
                            !std::isfinite(_value) || _owner == "Transform" ||
                            (object.component != _owner && std::ranges::find(_data.types, UTF8Text(_owner)) == _data.types.end()) ||
                            !ValidName(UTF8Text(_key)) || std::ranges::any_of(_data.values, [&](const auto& field)
                            {
                                return field.type == _owner && field.key == _key;
                            }))
                        {
                            throw std::runtime_error("Invalid component property");
                        }
                        _data.values.push_back({ UTF8Text(_owner), UTF8Text(_key), _value });
                    }
                }
                object.SetData(std::move(_data));
            }
            auto& _t = object.transform;
            for (auto* v : { &_t.position, &_t.rotation, &_t.scale })
            {
                for (auto* value : { &v->X, &v->Y, &v->Z })
                {
                    if (!(_in >> *value) || !std::isfinite(*value) || std::abs(*value) > 10000000.f)
                    {
                        throw std::runtime_error("Invalid transform");
                    }
                }
            }
        }
        if (_in >> _tag)
        {
            throw std::runtime_error("Unexpected project data");
        }
        return _scene;
    }
}
