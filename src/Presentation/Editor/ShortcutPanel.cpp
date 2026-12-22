#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Format.h"
#include "Domain/Std/Memory.h"
#include "Domain/Std/Text.h"
#include "Domain/Std/Values.h"

#include "ShortcutPanel.h"
#include <algorithm>
#include <format>
#include <stdexcept>

namespace FlintEngine::Editor
{
    using namespace UI;
    namespace
    {
        struct Grid
        {
            Rect header, rows, footer;
            si4 height, addWidth, switchWidth, checkWidth;
            bool compact;
            si4 left, width, headerWidth, capacity;

            Grid(const Tree& tree, size count)
                : header(tree.BoundsOf("shortcutHeader"))
                , rows(tree.BoundsOf("shortcutRows"))
                , footer(tree.BoundsOf("shortcutFooter"))
                , height(tree.StyleOf("shortcutRow").PixelHeight(24))
                , addWidth(tree.StyleOf("shortcutAdd").PixelWidth(30))
                , switchWidth(tree.StyleOf("shortcutLayer").PixelWidth(42))
                , checkWidth(tree.StyleOf("shortcutKey").PixelWidth(36))
                , compact(rows.width < 800)
                , left(FlintStd::min(tree.StyleOf("shortcutRow").PixelWidth(164), rows.width / (compact ? 3 : 5)))
                , width(FlintStd::max(1, (rows.width - left) / (compact ? 1 : 4)))
                , headerWidth(FlintStd::max(1, compact ? header.width / 4 : (header.width - left) / 4))
                , capacity(rows.height / height)
            {
                if (capacity && count > static_cast<size>(capacity) && rows.width > ScrollBar::Width)
                {
                    width = FlintStd::max(1, (rows.width - left - ScrollBar::Width) / (compact ? 1 : 4));
                }
            }
        };

        bool Inside(Rect bounds, si4 x, si4 y)
        {
            return x >= bounds.x && y >= bounds.y && x < bounds.x + bounds.width && y < bounds.y + bounds.height;
        }
    }

    ShortcutPanel::ShortcutPanel(Shortcuts& keys)
        : m_keys(keys)
    {
    }

    void ShortcutPanel::Refresh(const MenuBar& menu, const Definition& source)
    {
        m_entries = menu.Entries(source);
        m_panel = {};
        for (ui4 i = 0; i < source.elements.size(); ++i)
        {
            const auto& _node = source.elements[i];
            if (source.Get(_node.type) == "panel" && source.Get(_node.id) == "shortcuts")
            {
                m_panel = { i };
                break;
            }
        }
        Cancel();
        m_first = 0;
        Rebuild();
    }

    void ShortcutPanel::Rebuild()
    {
        m_rows.clear();
        for (size i = 0; i < m_entries.size(); ++i)
        {
            size _count = 1;
            for (auto layer : Shortcuts::Layers)
            {
                if (const auto* _keys = m_keys.Get(layer, m_entries[i].id))
                {
                    _count = FlintStd::max(_count, _keys->size());
                }
            }
            for (size j = 0; j < _count; ++j)
            {
                m_rows.push_back({ i, j });
            }
        }
    }

    Rect ShortcutPanel::Bounds(const Tree& tree) const
    {
        return m_panel == Index{} ? Rect{} : tree.Bounds(m_panel);
    }

    void ShortcutPanel::Cancel()
    {
        m_recording.reset();
        m_status = {};
    }

    bool ShortcutPanel::Scroll(const Tree& tree, si4 x, si4 y, si4 delta)
    {
        const auto _bounds = Bounds(tree);
        if (!Inside(_bounds, x, y))
        {
            return false;
        }
        Cancel();
        m_first = FlintStd::clamp(m_first + delta, 0,
                             FlintStd::max(0, static_cast<si4>(m_rows.size()) - Grid(tree, m_rows.size()).capacity));
        return true;
    }

    bool ShortcutPanel::Press(const Tree& tree, si4 x, si4 y, bool right)
    {
        const auto _bounds = Bounds(tree);
        Cancel();
        if (!Inside(_bounds, x, y))
        {
            return false;
        }
        try
        {
            Click(tree, _bounds, x - _bounds.x, y - _bounds.y, right);
        }
        catch (const FlintStd::exception& error)
        {
            m_status = UTF8Text(error.what());
        }
        return true;
    }

    void ShortcutPanel::Click(const Tree& tree, Rect bounds, si4 x, si4 y, bool right)
    {
        const Grid _grid(tree, m_rows.size());
        if (Inside(_grid.header, x + bounds.x, y + bounds.y))
        {
            const auto _offset = x - (_grid.compact ? 0 : _grid.left);
            if (_offset < 0 || _offset / _grid.headerWidth >= 4)
            {
                return;
            }
            const auto _layer = Shortcuts::Layers[_offset / _grid.headerWidth];
            if (_grid.compact && !right)
            {
                m_column = _layer;
            }
            else if (m_keys.Available(_layer))
            {
                m_keys.Toggle(_layer);
            }
            return;
        }
        if (!Inside(_grid.rows, x + bounds.x, y + bounds.y))
        {
            return;
        }
        const auto _row = (y + bounds.y - _grid.rows.y) / _grid.height;
        const auto _index = static_cast<size>(m_first + _row);
        if (_row >= _grid.capacity || _index >= m_rows.size() || x < _grid.left)
        {
            return;
        }
        const auto _col = (x - _grid.left) / _grid.width;
        if (_col >= (_grid.compact ? 1 : 4))
        {
            return;
        }
        const auto _layer = _grid.compact ? m_column : Shortcuts::Layers[_col];
        const auto& _line = m_rows[_index];
        const auto& _id = m_entries[_line.entry].id;
        const auto* _keys = m_keys.Get(_layer, _id);
        const auto _count = _keys ? _keys->size() : 0;
        const auto _local = (x - _grid.left) % _grid.width;
        const bool _add = _layer != Layer::Default && !_line.index && _local >= _grid.width - _grid.addWidth;
        if (!m_keys.Available(_layer))
        {
            m_status = UTF8Text("Layer unavailable. Open a project to enable Project.");
        }
        else if (right || (!_line.index && _local < _grid.switchWidth))
        {
            m_keys.Toggle(_layer, _id);
        }
        else if (!_add && _line.index < _count && _local >= _grid.switchWidth &&
                 (_local < _grid.switchWidth + _grid.checkWidth || _layer == Layer::Default))
        {
            m_keys.ToggleKey(_layer, _id, (*_keys)[_line.index]);
        }
        else if (_layer == Layer::Default)
        {
            m_status = UTF8Text("Default keys are read-only. Use an override to customize.");
        }
        else if (_add || !_line.index || _line.index < _count)
        {
            m_recording = Cell{ _line.entry, _layer, _add ? _count : _line.index };
            m_status = UTF8Text("Press a key or mouse side button    ·    Delete removes one    ·    Backspace "
                                "unbinds all    ·    Esc cancels");
        }
    }

    void ShortcutPanel::Record(const UTF8Text& key, bool remove, bool unbind)
    {
        if (!m_recording)
        {
            return;
        }
        const auto _cell = *m_recording;
        const auto& _id = m_entries[_cell.entry].id;
        try
        {
            if (unbind)
            {
                m_keys.Assign(_cell.layer, _id, UTF8Text{});
            }
            else if (remove)
            {
                m_keys.EditKey(_cell.layer, _id, _cell.index, FlintStd::nullopt);
            }
            else if (!key.Empty())
            {
                m_keys.EditKey(_cell.layer, _id, _cell.index, key);
            }
            else
            {
                m_status = UTF8Text("Use A-Z, 0-9, F1-F12 or mouse side buttons. F10 and Alt+F4 are reserved.");
                return;
            }
            Cancel();
            Rebuild();
            m_status = UTF8Text("Saved");
        }
        catch (const FlintStd::exception& error)
        {
            m_status = UTF8Text(error.what());
        }
    }

    void ShortcutPanel::Emit(DrawCommandBuffer& buffer, const Tree& tree, FlintEngine::List<ScrollBar>* bars)
    {
        const auto _b = Bounds(tree);
        const Grid _grid(tree, m_rows.size());
        if (_b.width < 40 || !_b.height)
        {
            return;
        }
        const auto& _rows = tree.StyleOf("shortcutRows");
        const auto& _rowStyle = tree.StyleOf("shortcutRow");
        const auto& _header = tree.StyleOf("shortcutHeader");
        const auto _text = _rows.color, _dim = _rowStyle.color, _accent = _header.color;
        const auto _base = _rows.background, _bar = _header.background,
                   _active = tree.StyleOf("shortcutKey").background;
        const auto _cell = [&](si4 x, si4 y, si4 w, si4 h, Color32 bg, Color32 fg, FlintStd::string label)
        {
            if (w <= 1 || h <= 1 || x < 0 || x + w > _b.width || y + h > _b.height)
            {
                return;
            }
            const Rect _rect{ x + _b.x, y + _b.y, w - 1, h - 1 };
            Style _style;
            _style.background = bg;
            _style.color = fg;
            buffer.Add(_rect, _style,
                       label.empty() ? Text{} : Text{ FlintStd::make_shared<const UTF8Text>(FlintStd::move(label)) });
        };
        if (!_grid.compact)
        {
            _cell(0, _grid.header.y - _b.y, _grid.left, _grid.header.height, _bar, _text, "Command");
        }
        constexpr const char* _names[]{ "Personal", "Project", "Editor", "Default" };
        for (auto layer : Shortcuts::Layers)
        {
            const auto _i = static_cast<si4>(layer);
            const auto _x = (_grid.compact ? 0 : _grid.left) + _i * _grid.headerWidth;
            const auto _state = !m_keys.Available(layer) ? "—" : m_keys.Enabled(layer) ? "On" : "Off";
            _cell(_x, _grid.header.y - _b.y, _grid.headerWidth, _grid.header.height,
                  _grid.compact && layer == m_column ? _active : _bar, m_keys.Enabled(layer) ? _accent : _dim,
                  FlintStd::format("{}  {}", _names[_i], _state));
        }
        const auto _count = static_cast<si4>(m_rows.size());
        m_first = FlintStd::clamp(m_first, 0, FlintStd::max(0, _count - _grid.capacity));
        ScrollBar::Emit(buffer, tree, bars, _grid.rows, _grid.capacity, m_rows.size(), m_first);
        for (si4 i = m_first; i < FlintStd::min(_count, m_first + _grid.capacity); ++i)
        {
            const auto& _row = m_rows[i];
            const auto& _entry = m_entries[_row.entry];
            const auto& _id = _entry.id;
            const auto _y = _grid.rows.y - _b.y + (i - m_first) * _grid.height;
            const auto _bg = _row.entry % 2 ? _base : _rowStyle.background;
            _cell(0, _y, _grid.left, _grid.height, _bg, _text,
                  !_row.index || i == m_first ? FlintStd::string(_entry.title.View()) : "");
            const auto _effective = m_keys.ActiveLayer(_id);
            for (auto layer : Shortcuts::Layers)
            {
                if (_grid.compact && layer != m_column)
                {
                    continue;
                }
                auto _x = _grid.left + (_grid.compact ? 0 : static_cast<si4>(layer) * _grid.width);
                const auto* _keys = m_keys.Get(layer, _id);
                const auto _n = _keys ? _keys->size() : 0;
                const bool _add = !_row.index && layer != Layer::Default && m_keys.Available(layer);
                auto _width = _grid.width - (_add ? _grid.addWidth : 0);
                const bool _capture = m_recording && m_recording->entry == _row.entry && m_recording->layer == layer;
                const bool _editing = _capture && m_recording->index == _row.index;
                if (!_row.index && m_keys.Available(layer))
                {
                    const bool _on = m_keys.Enabled(layer, _id);
                    _cell(_x, _y, _grid.switchWidth, _grid.height, _on ? _bar : _base, _on ? _accent : _dim,
                          _on ? "On" : "Off");
                }
                _x += _grid.switchWidth;
                _width -= _grid.switchWidth;
                const bool _selected = _effective == layer;
                if (_row.index < _n)
                {
                    const auto& _key = (*_keys)[_row.index];
                    const bool _muted = m_keys.Muted(layer, _id, _key);
                    const bool _conflict = _selected && !_muted && m_keys.Conflict(layer, _id, _key);
                    const auto _color = _editing               ? tree.StyleOf("shortcutRecording").background
                                        : _conflict            ? tree.StyleOf("shortcutConflict").background
                                        : _selected && !_muted ? _active
                                                               : _bg;
                    _cell(_x, _y, _grid.checkWidth, _grid.height, _color, _muted ? _dim : _accent,
                          _muted ? "Off" : "On");
                    const auto _prefix = _conflict ? "!  " : "";
                    _cell(_x + _grid.checkWidth, _y, _width - _grid.checkWidth, _grid.height, _color,
                          _selected && !_muted ? _text : _dim,
                          _editing ? "Press keys..." : _prefix + FlintStd::string(_key.View()));
                }
                else if (!_row.index)
                {
                    _cell(_x, _y, _width, _grid.height, _editing ? _active : _bg, _dim,
                          _editing ? "Press keys..."
                          : _keys  ? "Unbound"
                                   : "—");
                }
                if (_add)
                {
                    const bool _adding = _capture && m_recording->index == _n;
                    _cell(_x + _width, _y, _grid.addWidth, _grid.height, _adding ? _active : _bar, _accent,
                          _adding ? "…" : "+");
                }
            }
        }
        if (_grid.footer.height > 1)
        {
            _cell(
                0, _grid.footer.y - _b.y, _grid.footer.width, _grid.footer.height,
                tree.StyleOf("shortcutFooter").background, tree.StyleOf("shortcutFooter").color,
                m_status.Empty()
                    ? (_grid.compact
                           ? "Select a layer   ·   Right-click to toggle"
                           : "First switch: command     ·     Second: key     ·     +  Add     ·     Click key to edit")
                    : FlintStd::string(m_status.View()));
        }
    }
}
