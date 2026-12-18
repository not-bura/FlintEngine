#include "Runtime/SceneData.h"
#include "SceneSession.h"
#include <stdexcept>
#include <cmath>
#include <algorithm>
#include <set>
#include <iomanip>
#include <sstream>

namespace FlintEngine::Editor
{
    SceneSession::SceneSession()
        : m_objects(Runtime::SceneData::Defaults())
    {
    }

    SceneSession::SceneSession(Runtime::SceneObjects objects, size selected, bool active)
        : m_objects(std::move(objects))
        , m_selected(selected)
        , m_active(active)
    {
    }

    SceneSession SceneSession::ForPlayback() const
    {
        return SceneSession(m_objects, m_selected, m_active);
    }

    SceneSession SceneSession::Empty()
    {
        SceneSession _scene;
        _scene.m_active = false;
        return _scene;
    }

    const UTF8Text& SceneSession::CachedSnapshot() const&
    {
        if (m_snapshot.Empty())
        {
            m_snapshot = Serialize();
        }
        return m_snapshot;
    }

    UTF8Text SceneSession::Snapshot() const
    {
        return CachedSnapshot();
    }

    UTF8Text SceneSession::Serialize() const
    {
        std::ostringstream _out;
        _out.imbue(std::locale::classic());
        bool _extended = false;
        bool _properties = false;
        for (const auto& object : Objects())
        {
            if (!object.Values().empty())
            {
                _properties = true;
                _extended = true;
                break;
            }
            _extended |= !object.Additional().empty();
        }
        const bool _legacy = !_extended && Objects().size() == 3 && std::ranges::equal(
            Objects(), Runtime::SceneData::Defaults(), [](const auto& a, const auto& b)
            { return a.id == b.id && a.name == b.name && a.component == b.component && a.depth == b.depth; });
        _out << "FlintProject " << (_legacy ? 1 : _properties ? 4 : _extended ? 3 : 2) << ' ' << m_active << ' ' << m_selected;
        if (!_legacy)
        {
            _out << ' ' << Objects().size();
        }
        _out << '\n' << std::setprecision(9);
        for (const auto& object : Objects())
        {
            const auto& _t = object.transform;
            _out << object.id.View();
            if (!_legacy)
            {
                _out << ' ' << std::quoted(object.name.View()) << ' ' << std::quoted(object.component.View()) << ' '
                     << object.depth;
            }
            if (_extended)
            {
                _out << ' ' << object.Additional().size();
                for (const auto& type : object.Additional())
                {
                    _out << ' ' << std::quoted(type.View());
                }
            }
            if (_properties)
            {
                _out << ' ' << object.Values().size();
                for (const auto& field : object.Values())
                {
                    _out << ' ' << std::quoted(field.type.View()) << ' ' << std::quoted(field.key.View()) << ' ' << field.value;
                }
            }
            for (const auto& v : { _t.position, _t.rotation, _t.scale })
            {
                _out << ' ' << v.X << ' ' << v.Y << ' ' << v.Z;
            }
            _out << '\n';
        }
        return UTF8Text(_out.str());
    }

    SceneSession SceneSession::Restore(const UTF8Text& data)
    {
        auto _scene = Runtime::SceneData::Read(data);
        return SceneSession(Runtime::SceneObjects(std::move(_scene.objects)), _scene.selected, _scene.active);
    }

    const std::vector<SceneObject>& SceneSession::Objects() const
    {
        return m_objects.Read();
    }

    const SceneObject& SceneSession::Selected() const
    {
        return Objects().at(m_selected);
    }

    void SceneSession::Select(size index)
    {
        if (index >= Objects().size())
        {
            throw std::out_of_range("Unknown object");
        }
        if (m_selected != index)
        {
            m_snapshot = {};
            m_selected = index;
        }
    }

    bool SceneSession::Select(const EntityId& id)
    {
        const auto _found = std::ranges::find(Objects(), id, &SceneObject::id);
        if (_found == Objects().end())
        {
            return false;
        }
        Select(static_cast<size>(_found - Objects().begin()));
        return true;
    }

    bool SceneSession::SetValue(const ComponentValue& field)
    {
        if (!HasSelection() || !Selected().Has(field.type.View()) || field.type == "Transform" ||
            !Runtime::SceneData::ValidName(field.key) || !std::isfinite(field.value))
        {
            return false;
        }
        auto _next = Selected();
        auto _data = _next.extra ? *_next.extra : ComponentData{};
        const auto _it = std::ranges::find_if(_data.values, [&](const auto& item)
        {
            return item.type == field.type && item.key == field.key;
        });
        if (_it != _data.values.end())
        {
            _it->value = field.value;
        }
        else if (_data.values.size() < 256)
        {
            _data.values.push_back(field);
        }
        else
        {
            return false;
        }
        _next.SetData(std::move(_data));
        Commit({ m_selected, {}, {}, Operation::Property, Selected().name, field.key, { Selected(), _next } });
        return true;
    }

    bool SceneSession::SetComponent(const UTF8Text& type, bool present, std::span<const ComponentValue> defaults)
    {
        if (!HasSelection() || !Runtime::SceneData::ValidName(type) || type == "Transform" ||
            Selected().Has(type.View()) == present)
        {
            return false;
        }
        auto _next = Selected();
        auto _data = _next.extra ? *_next.extra : ComponentData{};
        auto& _types = _data.types;
        if (present)
        {
            if (_next.component == "Transform")
            {
                _next.component = type;
            }
            else if (_types.size() < 31)
            {
                _types.push_back(type);
            }
            else
            {
                return false;
            }
        }
        else if (_next.component == type)
        {
            if (_types.empty())
            {
                _next.component = UTF8Text("Transform");
            }
            else
            {
                _next.component = _types.front();
                _types.erase(_types.begin());
            }
        }
        else
        {
            std::erase(_types, type);
        }
        if (present)
        {
            if (_data.values.size() + defaults.size() > 256)
            {
                return false;
            }
            for (const auto& field : defaults)
            {
                if (field.type != type || !Runtime::SceneData::ValidName(field.key) || !std::isfinite(field.value) ||
                    std::ranges::any_of(_data.values, [&](const auto& item)
                    {
                        return item.type == type && item.key == field.key;
                    }))
                {
                    return false;
                }
                _data.values.push_back(field);
            }
        }
        else
        {
            std::erase_if(_data.values, [&](const auto& item) { return item.type == type; });
        }
        _next.SetData(std::move(_data));
        Commit({ m_selected, {}, {}, Operation::Components, Selected().name, type, { Selected(), _next } });
        return true;
    }

    void SceneSession::Change(const Transform& transform, Operation operation)
    {
        if (HasSelection() && (operation == Operation::Transform || operation == Operation::ResetTransform))
        {
            Commit({ m_selected, Selected().transform, transform, operation, Selected().name });
        }
    }

    // Children follow their parent in preorder. One contiguous range is one undoable edit.
    size SceneSession::BranchEnd() const
    {
        auto _end = m_selected + 1;
        while (_end < Objects().size() && Objects()[_end].depth > Selected().depth)
        {
            ++_end;
        }
        return _end;
    }

    void SceneSession::Create(bool child)
    {
        if (!m_active || (child && (!HasSelection() || Selected().depth >= 64)))
        {
            return;
        }
        SceneObject _item{ {}, UTF8Text("GameObject"), UTF8Text("Transform"), {}, child ? Selected().depth + 1 : 0 };
        Commit({ child ? BranchEnd() : Objects().size(),
                 {},
                 {},
                 Operation::Create,
                 _item.name,
                 {},
                 { _item },
                 m_selected });
    }

    void SceneSession::Duplicate()
    {
        if (!HasSelection())
        {
            return;
        }
        const auto _end = BranchEnd();
        std::vector<SceneObject> _branch(Objects().begin() + m_selected, Objects().begin() + _end);
        auto& _name = _branch.front().name;
        if (_name.View().size() <= 121)
        {
            _name = _name + UTF8Text(" (Copy)");
        }
        Commit({ _end, {}, {}, Operation::Duplicate, _name, {}, std::move(_branch), m_selected });
    }

    void SceneSession::Remove()
    {
        if (HasSelection())
        {
            std::vector<SceneObject> _branch(Objects().begin() + m_selected, Objects().begin() + BranchEnd());
            Commit({ m_selected, {}, {}, Operation::Delete, Selected().name, {}, std::move(_branch), m_selected });
        }
    }

    void SceneSession::Rename(const UTF8Text& name)
    {
        if (HasSelection() && Runtime::SceneData::ValidName(name) && name != Selected().name)
        {
            Commit({ m_selected, {}, {}, Operation::Rename, Selected().name, name });
        }
    }

    void SceneSession::Commit(Edit edit)
    {
        if (edit.operation == Operation::Create || edit.operation == Operation::Duplicate)
        {
            if (Objects().size() + edit.branch.size() > 4096)
            {
                return;
            }
            std::set<EntityId> _ids;
            for (const auto& object : Objects())
            {
                _ids.insert(object.id);
            }
            m_nextId = std::max(m_nextId, Objects().size());
            for (auto& object : edit.branch)
            {
                do
                {
                    object.id = UTF8Text("object" + std::to_string(++m_nextId));
                } while (_ids.contains(object.id));
            }
        }
        m_history.resize(m_cursor);
        m_history.push_back(std::move(edit));
        Redo();
    }

    void SceneSession::Apply(const Edit& edit, bool forward)
    {
        auto& _objects = m_objects.Write();
        m_snapshot = {};
        m_selected = edit.object;
        switch (edit.operation)
        {
        case Operation::Create:
        case Operation::Duplicate:
        case Operation::Delete:
            if (forward != (edit.operation == Operation::Delete))
            {
                _objects.insert(_objects.begin() + edit.object, edit.branch.begin(), edit.branch.end());
            }
            else
            {
                _objects.erase(_objects.begin() + edit.object, _objects.begin() + edit.object + edit.branch.size());
                m_selected = !forward            ? edit.previous
                             : _objects.empty() ? 0
                                                 : std::min(edit.object, _objects.size() - 1);
            }
            break;
        case Operation::Property:
        case Operation::Components:
            _objects[m_selected].component = edit.branch[forward].component;
            _objects[m_selected].extra = edit.branch[forward].extra;
            break;
        case Operation::Rename:
            _objects[m_selected].name = forward ? edit.newName : edit.name;
            break;
        default:
            _objects[m_selected].transform = forward ? edit.after : edit.before;
        }
    }

    void SceneSession::Seek(size cursor)
    {
        if (cursor > m_history.size())
        {
            throw std::out_of_range("Unknown history position");
        }
        while (m_cursor > cursor)
        {
            Undo();
        }
        while (m_cursor < cursor)
        {
            Redo();
        }
    }

    void SceneSession::Undo()
    {
        if (m_cursor)
        {
            const auto& _edit = m_history[--m_cursor];
            Apply(_edit, false);
        }
    }

    void SceneSession::Redo()
    {
        if (m_cursor < m_history.size())
        {
            const auto& _edit = m_history[m_cursor++];
            Apply(_edit, true);
        }
    }
}
