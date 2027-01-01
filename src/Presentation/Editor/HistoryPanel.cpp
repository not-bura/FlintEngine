#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Format.h"
#include "Domain/Std/Memory.h"

#include "Application/Editor/ComponentSchema.h"
#include "HistoryPanel.h"
#include <algorithm>
#include <format>

namespace FlintEngine::Editor
{
    namespace
    {
        UTF8Text Describe(const SceneSession& session, size index)
        {
            if (!session.Active())
            {
                return UTF8Text("No scene open");
            }
            if (!index)
            {
                return UTF8Text("Initial State");
            }
            const auto& _edit = session.History()[index - 1];
            const auto _name = _edit.name.View();
            using Operation = SceneSession::Operation;
            if (_edit.operation == Operation::Property)
            {
                return UTF8Text(FlintStd::format("{}    Set {}    ·    {}", index, _edit.newName.View(), _name));
            }
            if (_edit.operation == Operation::Components)
            {
                const auto _type = _edit.newName.View();
                const auto _verb = _edit.branch.back().Has(_type) ? "Add" : "Remove";
                return UTF8Text(FlintStd::format("{}    {} {}    ·    {}", index, _verb, _type, _name));
            }
            if (_edit.operation == Operation::Rename)
            {
                return UTF8Text(FlintStd::format("{}    Rename    {} → {}", index, _name, _edit.newName.View()));
            }
            if (_edit.operation == Operation::Create || _edit.operation == Operation::Duplicate || _edit.operation == Operation::Delete)
            {
                const auto _action = _edit.operation == Operation::Create   ? "Create"
                                     : _edit.operation == Operation::Delete ? "Delete"
                                                                     : "Duplicate";
                return UTF8Text(FlintStd::format("{}    {}    ·    {}", index, _action, _name));
            }
            if (_edit.operation == SceneSession::Operation::ResetTransform)
            {
                return UTF8Text(FlintStd::format("{}    Reset Transform    ·    {}", index, _name));
            }
            for (const auto& group : TRANSFORM_PROPERTIES)
            {
                for (size i = 0; i < 3; ++i)
                {
                    const auto _before = (_edit.before.*group.member).*AXES[i];
                    const auto _after = (_edit.after.*group.member).*AXES[i];
                    if (_before != _after)
                    {
                        return UTF8Text(FlintStd::format("{}    {} {}    ·    {}      {:.1f} → {:.1f}", index, group.label,
                                                    AXIS_NAMES[i], _name, _before, _after));
                    }
                }
            }
            return UTF8Text(FlintStd::format("{}    Transform    ·    {}", index, _name));
        }
    }

    bool HistoryPanel::Contains(si4 x, si4 y) const
    {
        return m_rows && x >= m_bounds.x && x < m_bounds.x + m_bounds.width && y >= m_bounds.y &&
               y < m_bounds.y + m_bounds.height;
    }

    void HistoryPanel::Arrange(UI::Tree& tree, const SceneSession& session)
    {
        m_rowHeight = tree.StyleOf("historyRow").PixelHeight(24);
        m_bounds = tree.Resolve(m_list) ? tree.Bounds(m_list.index) : UI::Rect{};
        const auto _rows = static_cast<size>(m_bounds.height / m_rowHeight);
        const auto _total = session.History().size() + 1;
        if (_rows && (_rows != m_rows || m_cursor != session.Cursor() || _total != m_total))
        {
            if (session.Cursor() < m_first)
            {
                m_first = session.Cursor();
            }
            else if (session.Cursor() >= m_first + _rows)
            {
                m_first = session.Cursor() + 1 - _rows;
            }
            m_first = FlintStd::min(m_first, _total > _rows ? _total - _rows : 0);
        }
        m_total = _total;
        m_rows = _rows;
        m_cursor = session.Cursor();
    }

    bool HistoryPanel::Scroll(si4 x, si4 y, si4 rows)
    {
        if (!Contains(x, y) || m_total <= m_rows)
        {
            return false;
        }
        m_first = static_cast<size>(FlintStd::clamp<si8>(static_cast<si8>(m_first) + rows, 0, m_total - m_rows));
        return true;
    }

    bool HistoryPanel::Seek(si4 x, si4 y, SceneSession& session) const
    {
        if (!Contains(x, y) || !session.Active())
        {
            return false;
        }
        const auto _row = static_cast<size>((y - m_bounds.y) / m_rowHeight);
        if (_row >= m_rows || m_first + _row > session.History().size())
        {
            return false;
        }
        session.Seek(m_first + _row);
        return true;
    }

    void HistoryPanel::Emit(UI::DrawCommandBuffer& buffer, const UI::Tree& tree, const SceneSession& session,
                            FlintEngine::List<ScrollBar>* bars) const
    {
        if (!m_rows || !m_bounds.width)
        {
            return;
        }
        const auto _bar = ScrollBar::Emit(buffer, tree, bars, m_bounds, m_rows, m_total, m_first);
        const auto _end = FlintStd::min(m_first + m_rows, session.History().size() + 1);
        for (size i = m_first; i < _end; ++i)
        {
            const UI::Rect _row{ m_bounds.x, m_bounds.y + static_cast<si4>(i - m_first) * m_rowHeight,
                                 m_bounds.width - _bar, m_rowHeight };
            const bool _current = session.Active() && i == session.Cursor();
            auto _style = tree.StyleOf("historyRow");
            if (i > session.Cursor())
            {
                _style.color = tree.StyleOf("historyFuture").color;
            }
            buffer.Add(_row, _style, FlintStd::make_shared<const UTF8Text>(Describe(session, i)), _current);
        }
    }
}
