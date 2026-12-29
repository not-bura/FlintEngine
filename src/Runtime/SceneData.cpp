#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Math.h"
#include "Domain/Std/Streams.h"
#include "Domain/Std/Text.h"

#include "SceneData.h"
#include "WorldDocument.h"
#include "Domain/Version.h"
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
        return name.View().size() <= 128 && name.View().find_first_not_of(' ') != FlintStd::string_view::npos &&
               FlintStd::ranges::none_of(name.View(), [](UTF8Char c) { return c.Value() < 32; });
    }

    FlintEngine::List<SceneObject> SceneData::Defaults()
    {
        return {
            { UTF8Text("camera"), UTF8Text("Main Camera"), UTF8Text("Camera"), { { 0, 1, -10 } } },
            { UTF8Text("light"), UTF8Text("Directional Light"), UTF8Text("Light"), { { 0, 3, 0 }, { 50, -30, 0 } } },
            { UTF8Text("cube"), UTF8Text("Cube"), UTF8Text("Mesh Renderer"), {} }
        };
    }

    SceneData SceneData::Read(const UTF8Text& data)
    {
        if (!data.View().starts_with("FlintProject"))
        {
            return WorldDocument::Read(data);
        }
        SceneData _scene;
        FlintStd::istringstream _in{ FlintStd::NativeString(data.View()) };
        _in.imbue(FlintStd::locale::classic());
        FlintStd::string _tag;
        FlintStd::string _version;
        if (!(_in >> _tag >> _version >> _scene.active >> _scene.selected) || _tag != "FlintProject" ||
            Version::Parse(_version) != ProjectVersion)
        {
            throw FlintStd::runtime_error("Invalid or unsupported Flint project");
        }
        size _objects{};
        if (!(_in >> _objects) || _objects > 4096)
        {
            throw FlintStd::runtime_error("Invalid object count");
        }
        _scene.objects.resize(_objects);
        if (_scene.selected >= FlintStd::max<size>(1, _scene.objects.size()))
        {
            throw FlintStd::runtime_error("Invalid selection");
        }
        FlintStd::set<EntityId> _ids;
        ui4 _maxDepth = 0;
        for (auto& object : _scene.objects)
        {
            FlintStd::string _name, _component;
            if (!(_in >> _tag >> FlintStd::quoted(_name) >> FlintStd::quoted(_component) >> object.depth) ||
                object.depth > _maxDepth || _tag.size() > 64 || _component.size() > 128)
            {
                throw FlintStd::runtime_error("Invalid scene object");
            }
            _maxDepth = FlintStd::min(64u, object.depth + 1);
            object.id = UTF8Text(_tag);
            object.name = UTF8Text(_name);
            object.component = UTF8Text(_component);
            if (!ValidName(object.id.value) || !_ids.insert(object.id).second || !ValidName(object.name) ||
                !ValidName(object.component))
            {
                throw FlintStd::runtime_error("Invalid scene metadata");
            }

            ui4 _count{};
            if (!(_in >> _count) || _count > 31)
            {
                throw FlintStd::runtime_error("Invalid component count");
            }
            FlintEngine::List<UTF8Text> _types;
            _types.reserve(_count);
            for (ui4 i = 0; i < _count; ++i)
            {
                FlintStd::string _type;
                if (!(_in >> FlintStd::quoted(_type)) || object.Has(_type) ||
                    FlintStd::ranges::find(_types, UTF8Text(_type)) != _types.end())
                {
                    throw FlintStd::runtime_error("Missing or duplicate component");
                }
                _types.emplace_back(FlintStd::move(_type));
                if (!ValidName(_types.back()))
                {
                    throw FlintStd::runtime_error("Invalid component");
                }
            }
            ComponentData _data{ FlintStd::move(_types) };
            ui4 _fields{};
            if (!(_in >> _fields) || _fields > 256)
            {
                throw FlintStd::runtime_error("Invalid property count");
            }
            for (ui4 i = 0; i < _fields; ++i)
            {
                FlintStd::string _owner, _key;
                sf4 _value{};
                if (!(_in >> FlintStd::quoted(_owner) >> FlintStd::quoted(_key) >> _value) || !FlintStd::isfinite(_value) ||
                    _owner == "Transform" ||
                    (object.component != _owner &&
                     FlintStd::ranges::find(_data.types, UTF8Text(_owner)) == _data.types.end()) ||
                    !ValidName(UTF8Text(_key)) ||
                    FlintStd::ranges::any_of(_data.values,
                                        [&](const auto& field) { return field.type == _owner && field.key == _key; }))
                {
                    throw FlintStd::runtime_error("Invalid component property");
                }
                _data.values.push_back({ UTF8Text(_owner), UTF8Text(_key), _value });
            }
            object.SetData(FlintStd::move(_data));
            auto& _t = object.transform;
            for (auto* v : { &_t.position, &_t.rotation, &_t.scale })
            {
                for (auto* value : { &v->X, &v->Y, &v->Z })
                {
                    if (!(_in >> *value) || !FlintStd::isfinite(*value) || FlintStd::abs(*value) > 10000000.f)
                    {
                        throw FlintStd::runtime_error("Invalid transform");
                    }
                }
            }
        }
        if (_in >> _tag)
        {
            throw FlintStd::runtime_error("Unexpected project data");
        }
        return _scene;
    }
}
