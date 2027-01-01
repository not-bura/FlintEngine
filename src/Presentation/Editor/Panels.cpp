#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Format.h"
#include "Domain/Std/Memory.h"
#include "Domain/Std/Text.h"

#include "Commands.h"
#include "Panels.h"
#include <algorithm>
#include <format>

namespace FlintEngine::Editor
{
    namespace
    {
        struct List
        {
            UI::Rect bounds;
            UI::PaintStyle style;
            si4 height;
            size capacity;

            List(const UI::Tree& tree, UTF8StringView id, UTF8StringView row)
                : bounds(tree.BoundsOf(id))
                , style(tree.StyleOf(row))
                , height(style.PixelHeight(24))
                , capacity(bounds.height / height)
            {
            }

            bool Contains(si4 x, si4 y) const
            {
                return x >= bounds.x && x < bounds.x + bounds.width && y >= bounds.y && y < bounds.y + bounds.height;
            }

            void Clamp(size& first, size count, si4 delta = 0) const
            {
                first = static_cast<size>(
                    FlintStd::clamp<si8>(static_cast<si8>(first) + delta, 0, count > capacity ? count - capacity : 0));
            }

            void Draw(UI::DrawCommandBuffer& buffer, size row, const UTF8Text& text, bool selected = false) const
            {
                auto _rect = bounds;
                _rect.y += static_cast<si4>(row) * height;
                _rect.height = height;
                buffer.Add(_rect, style, FlintStd::make_shared<const UTF8Text>(text), selected);
            }
        };
    }

    void Panels::Log(UTF8Text message, bool error)
    {
        if (m_primary)
        {
            m_primary->Log(FlintStd::move(message), error);
            return;
        }
        m_messages.push_front({ FlintStd::move(message), error });
        if (m_messages.size() > 512)
        {
            m_messages.pop_back();
        }
        m_log = 0;
    }

    size Panels::Messages() const
    {
        const auto& _log = LogEntries();
        size _count = 0;
        for (size i = 0; i < _log.size(); i += Repeats(i))
        {
            if (!m_errors || _log[i].error)
            {
                ++_count;
            }
        }
        return _count;
    }

    size Panels::Repeats(size index) const
    {
        const auto& _log = LogEntries();
        size _count = 1;
        while (m_collapse && index + _count < _log.size() &&
               _log[index].error == _log[index + _count].error && _log[index].text == _log[index + _count].text)
        {
            ++_count;
        }
        return _count;
    }

    void Panels::Browse(const Path& folder)
    {
        m_folder = folder;
        m_assets = 0;
        m_file.reset();
        m_files.clear();
        if (!folder.Empty())
        {
            try
            {
                m_files = IO::ListDirectory(folder);
            }
            catch (const FlintStd::exception&)
            {
                Log(UTF8Text("Cannot read directory: ") + folder.ToUTF8(), true);
            }
        }
    }

    void Panels::SetProject(const Path& project, const SceneSession& session)
    {
        if (project != m_project)
        {
            m_project = project;
            m_selected.reset();
            m_collapsed.clear();
            m_objects = 0;
            m_cursor = session.Cursor();
            Browse(project.Parent());
            if (!m_primary)
            {
                Log(project.Empty() ? UTF8Text("Empty workspace") : UTF8Text("Project: ") + project.ToUTF8());
            }
        }
    }

    void Panels::Refresh(const SceneSession& session)
    {
        if (m_primary)
        {
            SetProject(m_primary->m_project, session);
        }
        if (m_cursor != session.Cursor())
        {
            if (session.HasSelection() && !m_collapsed.empty())
            {
                auto _depth = session.Selected().depth;
                for (size i = session.Selection(); i && _depth; --i)
                {
                    const auto& _ancestor = session.Objects()[i - 1];
                    if (_ancestor.depth < _depth)
                    {
                        m_collapsed.erase(_ancestor.id);
                        _depth = _ancestor.depth;
                    }
                }
            }
            const auto _cursor = session.Cursor();
            if (m_primary)
            {
                m_cursor = _cursor;
                return;
            }
            if (_cursor < m_cursor)
            {
                Log(UTF8Text(FlintStd::format("History    {} → {}", m_cursor, _cursor)));
            }
            else
            {
                const auto& _edit = session.History()[_cursor - 1];
                using Operation = SceneSession::Operation;
                const auto _verb = _edit.operation == Operation::Create           ? "Create"
                                   : _edit.operation == Operation::Duplicate      ? "Duplicate"
                                   : _edit.operation == Operation::Delete         ? "Delete"
                                   : _edit.operation == Operation::Rename         ? "Rename"
                                   : _edit.operation == Operation::ResetTransform ? "Reset Transform"
                                                                           : "Transform";
                Log(UTF8Text(FlintStd::format("{}    {}", _verb, _edit.name.View())));
            }
            m_cursor = _cursor;
        }
    }

    bool Panels::Action(UTF8StringView id, SceneSession& session)
    {
        if (id.starts_with("shell"))
        {
            return Shells().Action(id, m_project);
        }
        if (id == "addObject" || id == "addChild")
        {
            ApplyEdit(session, id == "addChild" ? Editor::Action::CreateChild : Editor::Action::CreateObject);
        }
        else if (id == "duplicateObject")
        {
            ApplyEdit(session, Editor::Action::DuplicateObject);
        }
        else if (id == "deleteObject")
        {
            ApplyEdit(session, Editor::Action::DeleteObject);
        }
        else if (id == "projectRefresh")
        {
            Browse(m_folder);
        }
        else if (id == "projectUp")
        {
            if (m_folder != m_project.Parent())
            {
                Browse(m_folder.Parent());
            }
        }
        else if (id == "clearLog")
        {
            if (m_primary)
            {
                m_primary->Action(id, session);
            }
            else
            {
                m_messages.clear();
            }
            m_log = 0;
        }
        else if (id == "collapseLog")
        {
            m_collapse = !m_collapse;
            m_log = 0;
        }
        else if (id == "filterLog")
        {
            m_errors = !m_errors;
            m_log = 0;
        }
        else
        {
            return false;
        }
        return true;
    }

    UTF8Text Panels::Label(UTF8StringView id, bool dirty) const
    {
        if (id.starts_with("shell"))
        {
            return Shells().Label(id);
        }
        if (id == "filterLog")
        {
            return UTF8Text(m_errors ? "Errors" : "All");
        }
        if (id == "collapseLog")
        {
            return UTF8Text(m_collapse ? "Expand" : "Collapse");
        }
        if (id == "logCount")
        {
            return UTF8Text(FlintStd::format("{} messages", Messages()));
        }
        if (m_project.Empty())
        {
            return UTF8Text(id == "projectPath" ? "File > New Project or Open Project"
                                                : "Ctrl+S to save your work as a project");
        }
        if (id == "projectPath")
        {
            return m_folder.ToUTF8();
        }
        if (m_file)
        {
            const auto& _item = m_files[*m_file];
            return UTF8Text(FlintStd::format("{}    {} bytes", _item.name.View(), _item.bytes));
        }
        return UTF8Text(FlintStd::format("{} items    ·    {}", m_files.size(), dirty ? "Unsaved changes" : "Saved"));
    }

    FlintEngine::List<size> Panels::Visible(const SceneSession& session) const
    {
        FlintEngine::List<size> _visible;
        const auto& _objects = session.Objects();
        _visible.reserve(_objects.size());
        for (size i = 0; i < _objects.size();)
        {
            const auto& _parent = _objects[i];
            _visible.push_back(i++);
            if (m_collapsed.contains(_parent.id))
            {
                while (i < _objects.size() && _objects[i].depth > _parent.depth)
                {
                    ++i;
                }
            }
        }
        return _visible;
    }

    bool Panels::Press(const UI::Tree& tree, si4 x, si4 y, SceneSession& session)
    {
        const List _objects(tree, "objectList", "objectRow");
        const List _assets(tree, "assetList", "assetRow");
        if (_objects.Contains(x, y) && session.Active())
        {
            const size _row = (y - _objects.bounds.y) / _objects.height;
            const auto _visible = Visible(session);
            if (_row < _objects.capacity && m_objects + _row < _visible.size())
            {
                const auto _index = _visible[m_objects + _row];
                session.Select(_index);
                const auto& _object = session.Selected();
                const auto _indent = FlintStd::min(_objects.bounds.width / 2, static_cast<si4>(_object.depth) * 14);
                if (_index + 1 < session.Objects().size() && session.Objects()[_index + 1].depth > _object.depth &&
                    x < _objects.bounds.x + _indent + 28)
                {
                    if (!m_collapsed.erase(_object.id))
                    {
                        m_collapsed.insert(_object.id);
                    }
                }
            }
            return true;
        }
        if (_assets.Contains(x, y))
        {
            const size _row = (y - _assets.bounds.y) / _assets.height;
            if (_row < _assets.capacity && m_assets + _row < m_files.size())
            {
                const auto& _entry = m_files[m_assets + _row];
                if (_entry.folder)
                {
                    Browse(m_folder.Join(_entry.name));
                }
                else
                {
                    m_file = m_assets + _row;
                }
            }
            return true;
        }
        return false;
    }

    bool Panels::Scroll(const UI::Tree& tree, si4 x, si4 y, si4 delta, const SceneSession& session)
    {
        const List _objects(tree, "objectList", "objectRow");
        const List _assets(tree, "assetList", "assetRow");
        const List _terminal(tree, "shellOutput", "shellRow");
        if (auto _shell = Shells().Current(); _shell && _terminal.Contains(x, y))
        {
            _terminal.Clamp(_shell->scroll, _shell->Count(), -delta);
            return true;
        }
        const List _log(tree, "logList", "logRow");
        if (_objects.Contains(x, y))
        {
            _objects.Clamp(m_objects, Visible(session).size(), delta);
        }
        else if (_assets.Contains(x, y))
        {
            _assets.Clamp(m_assets, m_files.size(), delta);
        }
        else if (_log.Contains(x, y))
        {
            _log.Clamp(m_log, Messages(), delta);
        }
        else
        {
            return false;
        }
        return true;
    }

    void Panels::Emit(UI::DrawCommandBuffer& buffer, const UI::Tree& tree, const SceneSession& session,
                      FlintEngine::List<ScrollBar>* bars)
    {
        List _objects(tree, "objectList", "objectRow");
        if (_objects.capacity && session.Active())
        {
            const auto _visible = Visible(session);
            if (m_selected != session.Selection())
            {
                m_selected = session.Selection();
                const size _index = FlintStd::ranges::lower_bound(_visible, *m_selected) - _visible.begin();
                m_objects =
                    FlintStd::clamp(m_objects, _index + 1 > _objects.capacity ? _index + 1 - _objects.capacity : 0, _index);
            }
            _objects.Clamp(m_objects, _visible.size());
            _objects.bounds.width -=
                ScrollBar::Emit(buffer, tree, bars, _objects.bounds, _objects.capacity, _visible.size(), m_objects);
            for (size i = m_objects; i < FlintStd::min(_visible.size(), m_objects + _objects.capacity); ++i)
            {
                const auto _index = _visible[i];
                const auto& _object = session.Objects()[_index];
                const bool _parent =
                    _index + 1 < session.Objects().size() && session.Objects()[_index + 1].depth > _object.depth;
                auto _row = _objects;
                const auto _indent = FlintStd::min(_row.bounds.width / 2, static_cast<si4>(_object.depth) * 14);
                _row.bounds.x += _indent;
                _row.bounds.width -= _indent;
                _row.Draw(buffer, i - m_objects,
                          _parent ? UTF8Text(m_collapsed.contains(_object.id) ? "▸  " : "▾  ") + _object.name
                                  : _object.name,
                          _index == session.Selection());
            }
        }
        auto _assets = List(tree, "assetList", "assetRow");
        if (_assets.capacity)
        {
            _assets.Clamp(m_assets, m_files.size());
            _assets.bounds.width -=
                ScrollBar::Emit(buffer, tree, bars, _assets.bounds, _assets.capacity, m_files.size(), m_assets);
            for (size i = m_assets; i < FlintStd::min(m_files.size(), m_assets + _assets.capacity); ++i)
            {
                const auto& _item = m_files[i];
                _assets.style.color = tree.StyleOf(_item.folder ? "folderRow" : "assetRow").color;
                _assets.Draw(buffer, i - m_assets, _item.folder ? UTF8Text("▸  ") + _item.name : _item.name,
                             m_file == i);
            }
        }
        const List _terminal(tree, "shellOutput", "shellRow");
        if (auto _shell = Shells().Current(); _shell && _terminal.capacity)
        {
            _shell->Resize((_terminal.bounds.width - 16) / 9, static_cast<si4>(_terminal.capacity));
            _terminal.Clamp(_shell->scroll, _shell->Count());
            const auto _end = _shell->Count() - _shell->scroll;
            const auto _start = _end - FlintStd::min(_end, _terminal.capacity);
            for (size i = _start; i < _end; ++i)
            {
                _terminal.Draw(buffer, i - _start, _shell->Line(i));
            }
        }
        auto _log = List(tree, "logList", "logRow");
        if (_log.capacity)
        {
            _log.Clamp(m_log, Messages());
            _log.bounds.width -= ScrollBar::Emit(buffer, tree, bars, _log.bounds, _log.capacity, Messages(), m_log);
            size _index = 0;
            const auto& _entries = LogEntries();
            for (size i = 0; i < _entries.size();)
            {
                const auto& _entry = _entries[i];
                const auto _count = Repeats(i);
                i += _count;
                if (m_errors && !_entry.error)
                {
                    continue;
                }
                if (_index >= m_log + _log.capacity)
                {
                    break;
                }
                if (_index >= m_log)
                {
                    _log.style.color = tree.StyleOf(_entry.error ? "errorRow" : "logRow").color;
                    _log.Draw(buffer, _index - m_log, _count == 1 ? _entry.text :
                              UTF8Text(FlintStd::format("({}) {}", _count, _entry.text.View())));
                }
                ++_index;
            }
        }
    }
}
