#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Streams.h"
#include "Domain/Std/Text.h"

#include <algorithm>
#include "Presentation/Editor/ComponentCatalog.h"
#include "Application/Editor/ComponentSchema.h"
#include "SceneReport.h"
#include "Domain/Version.h"
#include "Domain/Scene/WorldTransforms.h"
#include <iomanip>
#include <ostream>

namespace FlintEngine::Editor
{
    namespace
    {
        void WriteVector(FlintStd::ostream& output, const Vector3& value)
        {
            output << '[' << value.X << ',' << value.Y << ',' << value.Z << ']';
        }
    }

    void InspectScene(const SceneSession& scene, FlintStd::ostream& output)
    {
        const auto _fields = Components();
        Runtime::WorldTransforms _world;
        const auto& _objects = scene.Objects();
        _world.Update(_objects);
        output << FlintStd::setprecision(9) << R"({"version":")" << SCENE_REPORT_VERSION.ToString() << R"(","selected":)";
        if (scene.HasSelection())
        {
            output << FlintStd::quoted(scene.Selected().id.View());
        }
        else
        {
            output << "null";
        }
        if (const auto* _document = scene.World())
        {
            const auto& _root = _document->root;
            output << R"(,"world":{"id":)" << std::quoted(_root.Text("id"))
                   << R"(,"name":)" << std::quoted(_root.Text("name")) << R"(,"components":[)";
            for (::size i = 0; i < _root.children.size(); ++i)
            {
                if (i)
                {
                    output << ',';
                }
                output << std::quoted(_root.children[i].type);
            }
            output << "]}";
        }
        output << R"(,"properties":{"Transform":[)";
        bool _first = true;
        for (const auto& group : TRANSFORM_PROPERTIES)
        {
            for (const auto axis : AXIS_NAMES)
            {
                if (!_first)
                {
                    output << ',';
                }
                _first = false;
                output << R"({"key":")" << group.key << axis << R"(","type":"float","step":)" << group.step << '}';
            }
        }
        UTF8StringView _type = "Transform";
        for (const auto& field : _fields)
        {
            if (_type != field.initial.type.View())
            {
                _type = field.initial.type.View();
                output << "]," << FlintStd::quoted(_type) << ":[";
            }
            else
            {
                output << ',';
            }
            output << R"({"key":)" << FlintStd::quoted(field.initial.key.View())
                   << R"(,"type":)" << FlintStd::quoted(field.kind.View()) << R"(,"label":)" << FlintStd::quoted(field.label.View())
                   << R"(,"default":)" << field.initial.value << R"(,"min":)" << field.minimum
                   << R"(,"max":)" << field.maximum << '}';
        }
        output << R"(]},"entities":[)";
        for (size i = 0; i < _objects.size(); ++i)
        {
            const auto& _object = _objects[i];
            if (i)
            {
                output << ',';
            }
            output << R"({"id":)" << FlintStd::quoted(_object.id.View()) << R"(,"name":)" << FlintStd::quoted(_object.name.View())
                   << R"(,"parent":)";
            if (_world.Parent(i) == Runtime::WorldTransforms::ROOT)
            {
                output << "null";
            }
            else
            {
                output << FlintStd::quoted(_objects[_world.Parent(i)].id.View());
            }
            output << R"(,"components":["Transform")";
            if (_object.component != "Transform")
            {
                output << ',' << FlintStd::quoted(_object.component.View());
            }
            for (const auto& type : _object.Additional())
            {
                output << ',' << FlintStd::quoted(type.View());
            }
            output << R"(],"values":[)";
            bool _comma = false;
            const auto _write = [&](const ComponentValue& entry)
            {
                if (_comma)
                {
                    output << ',';
                }
                _comma = true;
                output << R"({"component":)" << FlintStd::quoted(entry.type.View())
                       << R"(,"key":)" << FlintStd::quoted(entry.key.View()) << R"(,"value":)" << entry.value << '}';
            };
            for (const auto& value : _object.Values())
            {
                _write(value);
            }
            for (const auto& field : _fields)
            {
                const auto& _initial = field.initial;
                if (_object.Has(_initial.type.View()) && FlintStd::ranges::none_of(_object.Values(), [&](const auto& item)
                {
                    return item.type == _initial.type && item.key == _initial.key;
                }))
                {
                    _write(_initial);
                }
            }
            output << ']';
            for (const auto& group : TRANSFORM_PROPERTIES)
            {
                output << ',' << FlintStd::quoted(group.key) << ':';
                WriteVector(output, _object.transform.*group.member);
            }
            output << R"(,"worldMatrix":[)";
            for (ui4 j = 0; j < 16; ++j)
            {
                if (j)
                {
                    output << ',';
                }
                output << _world.World(i).values[j];
            }
            output << "]}";
        }
        output << "]}\n";
    }
}
