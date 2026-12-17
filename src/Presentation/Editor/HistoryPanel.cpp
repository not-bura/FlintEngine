#include "HistoryPanel.h"
#include <algorithm>
#include <format>

namespace FlintEngine::Editor
{
    namespace
    {
        Utf8Text Describe(const SceneSession& session, size index)
        {
            if (!session.Active())
            {
                return Utf8Text("No scene open");
            }
            if (!index)
            {
                return Utf8Text("Initial State");
            }
            const auto& _edit = session.History()[index - 1];
            const auto _name = _edit.name.View();
            using Op = SceneSession::Operation;
            if (_edit.operation == Op::Rename)
            {
                return Utf8Text(std::format("{}    Rename    {} → {}", index, _name, _edit.newName.View()));
            }
            if (_edit.operation == Op::Create || _edit.operation == Op::Duplicate || _edit.operation == Op::Delete)
            {
                const auto _action = _edit.operation == Op::Create   ? "Create"
                                     : _edit.operation == Op::Delete ? "Delete"
                                                                     : "Duplicate";
                return Utf8Text(std::format("{}    {}    ·    {}", index, _action, _name));
            }
            if (_edit.operation == SceneSession::Operation::ResetTransform)
            {
                return Utf8Text(std::format("{}    Reset Transform    ·    {}", index, _name));
            }
            struct Group
            {
                const char* name;
                Vector3 Transform::* member;
            };
            constexpr Group _groups[]{ { "Position", &Transform::position },
                                       { "Rotation", &Transform::rotation },
                                       { "Scale", &Transform::scale } };
            constexpr sf4 Vector3::* _axes[]{ &Vector3::X, &Vector3::Y, &Vector3::Z };
            for (const auto& group : _groups)
            {
                for (size i = 0; i < 3; ++i)
                {
                    const auto _before = (_edit.before.*group.member).*_axes[i];
                    const auto _after = (_edit.after.*group.member).*_axes[i];
                    if (_before != _after)
                    {
                        return Utf8Text(std::format("{}    {} {}    ·    {}      {:.1f} → {:.1f}", index, group.name,
                                                    "XYZ"[i], _name, _before, _after));
                    }
                }
            }
            return Utf8Text(std::format("{}    Transform    ·    {}", index, _name));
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
            m_first = std::min(m_first, _total > _rows ? _total - _rows : 0);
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
        m_first = static_cast<size>(std::clamp<si8>(static_cast<si8>(m_first) + rows, 0, m_total - m_rows));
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

    void HistoryPanel::Emit(UI::DrawCommandBuffer& buffer, const UI::Tree& tree, const SceneSession& session) const
    {
        if (!m_rows || !m_bounds.width)
        {
            return;
        }
        const auto _end = std::min(m_first + m_rows, session.History().size() + 1);
        for (size i = m_first; i < _end; ++i)
        {
            const UI::Rect _row{ m_bounds.x, m_bounds.y + static_cast<si4>(i - m_first) * m_rowHeight, m_bounds.width,
                                 m_rowHeight };
            const bool _current = session.Active() && i == session.Cursor();
            auto _style = tree.StyleOf("historyRow");
            if (i > session.Cursor())
            {
                _style.color = tree.StyleOf("historyFuture").color;
            }
            buffer.Add(_row, _style, std::make_shared<const Utf8Text>(Describe(session, i)), _current);
        }
        if (m_total > m_rows && m_bounds.width >= 6)
        {
            const auto _height = std::max(8, static_cast<si4>(m_bounds.height * m_rows / m_total));
            const auto _offset = static_cast<si4>((m_bounds.height - _height) * m_first / (m_total - m_rows));
            buffer.Add({ m_bounds.x + m_bounds.width - 5, m_bounds.y + _offset, 3, _height },
                       tree.StyleOf("historyThumb"));
        }
    }
}
