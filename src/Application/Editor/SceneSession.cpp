#include "SceneSession.h"
#include <stdexcept>
#include <cmath>
#include <algorithm>
#include <set>
#include <iomanip>
#include <sstream>

namespace FlintEngine::Editor
{
    namespace
    {
        bool ValidName(const UTF8Text& name)
        {
            return name.View().size() <= 128 && name.View().find_first_not_of(' ') != std::string_view::npos &&
                   std::ranges::none_of(name.View(), [](unsigned char c) { return c < 32; });
        }
    }

    SceneSession::SceneSession()
        : m_objects{
            { UTF8Text("camera"), UTF8Text("Main Camera"), UTF8Text("Camera"), { { 0, 1, -10 } } },
            { UTF8Text("light"), UTF8Text("Directional Light"), UTF8Text("Light"), { { 0, 3, 0 }, { 50, -30, 0 } } },
            { UTF8Text("cube"), UTF8Text("Cube"), UTF8Text("Mesh Renderer"), {} }
        }
    {
    }

    SceneSession::SceneSession(const std::vector<SceneObject>& objects, size selected, bool active)
        : m_objects(objects)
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
        const SceneSession _defaults;
        const bool _legacy = std::ranges::equal(
            m_objects, _defaults.m_objects, [](const auto& a, const auto& b)
            { return a.id == b.id && a.name == b.name && a.component == b.component && a.depth == b.depth; });
        _out << "FlintProject " << (_legacy ? 1 : 2) << ' ' << m_active << ' ' << m_selected;
        if (!_legacy)
        {
            _out << ' ' << m_objects.size();
        }
        _out << '\n' << std::setprecision(9);
        for (const auto& object : m_objects)
        {
            const auto& _t = object.transform;
            _out << object.id.View();
            if (!_legacy)
            {
                _out << ' ' << std::quoted(object.name.View()) << ' ' << std::quoted(object.component.View()) << ' '
                     << object.depth;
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
        SceneSession _scene;
        std::istringstream _in{ std::string(data.View()) };
        _in.imbue(std::locale::classic());
        std::string _tag;
        si4 _version{};
        if (!(_in >> _tag >> _version >> _scene.m_active >> _scene.m_selected) || _tag != "FlintProject" ||
            (_version != 1 && _version != 2))
        {
            throw std::runtime_error("Invalid or unsupported Flint project");
        }
        if (_version == 2)
        {
            size _count;
            if (!(_in >> _count) || _count > 4096 || !_scene.m_active)
            {
                throw std::runtime_error("Invalid object count");
            }
            _scene.m_objects.resize(_count);
        }
        if (_scene.m_selected >= std::max<size>(1, _scene.m_objects.size()))
        {
            throw std::runtime_error("Invalid selection");
        }
        std::set<UTF8Text> _ids;
        ui4 _maxDepth = 0;
        for (auto& object : _scene.m_objects)
        {
            if (_version == 2)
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
                if (!_ids.insert(object.id).second || !ValidName(object.name) || !ValidName(object.component))
                {
                    throw std::runtime_error("Invalid scene metadata");
                }
            }
            else if (!(_in >> _tag) || _tag != object.id)
            {
                throw std::runtime_error("Invalid scene object");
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

    const std::vector<SceneObject>& SceneSession::Objects() const
    {
        return m_objects;
    }

    const SceneObject& SceneSession::Selected() const
    {
        return m_objects.at(m_selected);
    }

    void SceneSession::Select(size index)
    {
        if (index >= m_objects.size())
        {
            throw std::out_of_range("Unknown object");
        }
        if (m_selected != index)
        {
            m_snapshot = {};
            m_selected = index;
        }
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
        while (_end < m_objects.size() && m_objects[_end].depth > Selected().depth)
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
        Commit({ child ? BranchEnd() : m_objects.size(),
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
        std::vector<SceneObject> _branch(m_objects.begin() + m_selected, m_objects.begin() + _end);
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
            std::vector<SceneObject> _branch(m_objects.begin() + m_selected, m_objects.begin() + BranchEnd());
            Commit({ m_selected, {}, {}, Operation::Delete, Selected().name, {}, std::move(_branch), m_selected });
        }
    }

    void SceneSession::Rename(const UTF8Text& name)
    {
        if (HasSelection() && ValidName(name) && name != Selected().name)
        {
            Commit({ m_selected, {}, {}, Operation::Rename, Selected().name, name });
        }
    }

    void SceneSession::Commit(Edit edit)
    {
        if (edit.operation == Operation::Create || edit.operation == Operation::Duplicate)
        {
            if (m_objects.size() + edit.branch.size() > 4096)
            {
                return;
            }
            std::set<UTF8Text> _ids;
            for (const auto& object : m_objects)
            {
                _ids.insert(object.id);
            }
            size _suffix = m_objects.size();
            for (auto& object : edit.branch)
            {
                do
                {
                    object.id = UTF8Text("object" + std::to_string(++_suffix));
                } while (_ids.contains(object.id));
            }
        }
        m_history.resize(m_cursor);
        m_history.push_back(std::move(edit));
        Redo();
    }

    void SceneSession::Apply(const Edit& edit, bool forward)
    {
        m_snapshot = {};
        m_selected = edit.object;
        switch (edit.operation)
        {
        case Operation::Create:
        case Operation::Duplicate:
        case Operation::Delete:
            if (forward != (edit.operation == Operation::Delete))
            {
                m_objects.insert(m_objects.begin() + edit.object, edit.branch.begin(), edit.branch.end());
            }
            else
            {
                m_objects.erase(m_objects.begin() + edit.object, m_objects.begin() + edit.object + edit.branch.size());
                m_selected = !forward            ? edit.previous
                             : m_objects.empty() ? 0
                                                 : std::min(edit.object, m_objects.size() - 1);
            }
            break;
        case Operation::Rename:
            m_objects[m_selected].name = forward ? edit.newName : edit.name;
            break;
        default:
            m_objects[m_selected].transform = forward ? edit.after : edit.before;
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
