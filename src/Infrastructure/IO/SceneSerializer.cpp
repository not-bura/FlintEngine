#include "Application/Scene/SceneSerializer.h"
#include "Domain/Collections/Span.hpp"
#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Math.h"
#include "Domain/Std/Streams.h"
#include "Domain/Std/Text.h"

#include "Application/Scene/WorldDocument.h"
#include "Domain/Version.h"
#include <algorithm>
#include <cmath>
#include <iomanip>
#include <set>
#include <sstream>
#include <stdexcept>

namespace FlintEngine::Runtime
{
    SceneData SceneSerializer::Read(const UTF8Text& data, FlintStd::shared_ptr<const WorldDocument>* world)
    {
        if (!data.View().starts_with("FlintProject"))
        {
            return WorldDocument::Read(data, world);
        }
        SceneData _scene;
        FlintStd::istringstream _in{ FlintStd::NativeString(data.View()) };
        _in.imbue(FlintStd::locale::classic());
        UTF8String _tag;
        UTF8String _version;
        if (!(_in >> _tag >> _version >> _scene.active >> _scene.selected) || _tag != "FlintProject" ||
            Version::Parse(_version) != PROJECT_VERSION)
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
            UTF8String _name, _component;
            if (!(_in >> _tag >> FlintStd::quoted(_name) >> FlintStd::quoted(_component) >> object.depth) ||
                object.depth > _maxDepth || _tag.size() > 64 || _component.size() > 128)
            {
                throw FlintStd::runtime_error("Invalid scene object");
            }
            _maxDepth = FlintStd::min(64u, object.depth + 1);
            object.id = UTF8Text(_tag);
            object.name = UTF8Text(_name);
            object.component = UTF8Text(_component);
            if (!SceneData::ValidName(object.id.value) || !_ids.insert(object.id).second || !SceneData::ValidName(object.name) ||
                !SceneData::ValidName(object.component))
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
                UTF8String _type;
                if (!(_in >> FlintStd::quoted(_type)) || object.Has(_type) ||
                    FlintStd::ranges::find(_types, UTF8Text(_type)) != _types.end())
                {
                    throw FlintStd::runtime_error("Missing or duplicate component");
                }
                _types.emplace_back(FlintStd::move(_type));
                if (!SceneData::ValidName(_types.back()))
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
                UTF8String _owner, _key;
                sf4 _value{};
                if (!(_in >> FlintStd::quoted(_owner) >> FlintStd::quoted(_key) >> _value) || !FlintStd::isfinite(_value) ||
                    _owner == "Transform" ||
                    (object.component != _owner &&
                     FlintStd::ranges::find(_data.types, UTF8Text(_owner)) == _data.types.end()) ||
                    !SceneData::ValidName(UTF8Text(_key)) ||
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
        if (world)
        {
            world->reset();
        }
        return _scene;
    }

    UTF8Text SceneSerializer::Write(Span<const SceneObject> objects, ::size selected, bool active,
                                    const WorldDocument* world)
    {
        if (world)
        {
            return world->Write(objects);
        }
        FlintStd::ostringstream _out;
        _out.imbue(FlintStd::locale::classic());
        _out << "FlintProject " << PROJECT_VERSION.ToString() << ' ' << active << ' ' << selected << ' '
             << objects.size() << '\n' << FlintStd::setprecision(9);
        for (const auto& object : objects)
        {
            const auto& _t = object.transform;
            _out << object.id.View() << ' ' << FlintStd::quoted(object.name.View()) << ' '
                 << FlintStd::quoted(object.component.View()) << ' ' << object.depth << ' ' << object.Additional().size();
            for (const auto& type : object.Additional())
            {
                _out << ' ' << FlintStd::quoted(type.View());
            }
            _out << ' ' << object.Values().size();
            for (const auto& field : object.Values())
            {
                _out << ' ' << FlintStd::quoted(field.type.View()) << ' ' << FlintStd::quoted(field.key.View()) << ' '
                     << field.value;
            }
            for (const auto& v : { _t.position, _t.rotation, _t.scale })
            {
                _out << ' ' << v.X << ' ' << v.Y << ' ' << v.Z;
            }
            _out << '\n';
        }
        return UTF8Text(FlintStd::FromNativeString(_out.str()));
    }
}
