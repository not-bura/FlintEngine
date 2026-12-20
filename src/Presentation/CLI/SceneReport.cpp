#include <algorithm>
#include "Presentation/Editor/ComponentCatalog.h"
#include "Application/Editor/ComponentSchema.h"
#include "SceneReport.h"
#include "Domain/Version.h"
#include "Runtime/WorldTransforms.h"
#include <iomanip>
#include <ostream>

namespace FlintEngine::Editor
{
    namespace
    {
        void WriteVector(std::ostream& output, const Vector3& value)
        {
            output << '[' << value.X << ',' << value.Y << ',' << value.Z << ']';
        }
    }

    void InspectScene(const SceneSession& scene, std::ostream& output)
    {
        const auto _fields = Components();
        Runtime::WorldTransforms _world;
        const auto& _objects = scene.Objects();
        _world.Update(_objects);
        output << std::setprecision(9) << R"({"version":")" << SceneReportVersion.ToString() << R"(","selected":)";
        if (scene.HasSelection())
        {
            output << std::quoted(scene.Selected().id.View());
        }
        else
        {
            output << "null";
        }
        output << R"(,"properties":{"Transform":[)";
        bool _first = true;
        for (const auto& group : TransformProperties)
        {
            for (const auto axis : AxisNames)
            {
                if (!_first)
                {
                    output << ',';
                }
                _first = false;
                output << R"({"key":")" << group.key << axis << R"(","type":"float","step":)" << group.step << '}';
            }
        }
        std::string_view _type = "Transform";
        for (const auto& field : _fields)
        {
            if (_type != field.initial.type.View())
            {
                _type = field.initial.type.View();
                output << "]," << std::quoted(_type) << ":[";
            }
            else
            {
                output << ',';
            }
            output << R"({"key":)" << std::quoted(field.initial.key.View())
                   << R"(,"type":)" << std::quoted(field.kind.View()) << R"(,"label":)" << std::quoted(field.label.View())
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
            output << R"({"id":)" << std::quoted(_object.id.View()) << R"(,"name":)" << std::quoted(_object.name.View())
                   << R"(,"parent":)";
            if (_world.Parent(i) == Runtime::WorldTransforms::Root)
            {
                output << "null";
            }
            else
            {
                output << std::quoted(_objects[_world.Parent(i)].id.View());
            }
            output << R"(,"components":["Transform")";
            if (_object.component != "Transform")
            {
                output << ',' << std::quoted(_object.component.View());
            }
            for (const auto& type : _object.Additional())
            {
                output << ',' << std::quoted(type.View());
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
                output << R"({"component":)" << std::quoted(entry.type.View())
                       << R"(,"key":)" << std::quoted(entry.key.View()) << R"(,"value":)" << entry.value << '}';
            };
            for (const auto& value : _object.Values())
            {
                _write(value);
            }
            for (const auto& field : _fields)
            {
                const auto& _initial = field.initial;
                if (_object.Has(_initial.type.View()) && std::ranges::none_of(_object.Values(), [&](const auto& item)
                {
                    return item.type == _initial.type && item.key == _initial.key;
                }))
                {
                    _write(_initial);
                }
            }
            output << ']';
            for (const auto& group : TransformProperties)
            {
                output << ',' << std::quoted(group.key) << ':';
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
