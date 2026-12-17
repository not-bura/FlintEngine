#include "Menu.h"
#include <algorithm>
#include <stdexcept>

namespace FlintEngine::Editor
{
    using namespace UI;
    namespace
    {
        Command ResolveCommand(const Definition& source, const Element& item)
        {
            for (ui4 i = 0; i < item.m_propertyCount; ++i)
            {
                const auto& _property = source.m_properties[item.m_propertyStart + i];
                if (source.Get(_property.m_name) != "command")
                {
                    continue;
                }
                const auto* _id = std::get_if<StringId>(&_property.m_value);
                if (!_id)
                {
                    break;
                }
                const auto& _name = source.Get(*_id);
                if (_name == "undo")
                {
                    return { Action::Undo };
                }
                if (_name == "redo")
                {
                    return { Action::Redo };
                }
                if (_name == "reset")
                {
                    return { Action::ResetTransform };
                }
                if (_name == "layout")
                {
                    return { Action::ResetLayout };
                }
                if (_name == "reload")
                {
                    return { Action::Reload };
                }
                if (_name == "exit")
                {
                    return { Action::Exit };
                }
                if (_name.starts_with("show-"))
                {
                    for (ui4 j = 0; j < source.m_elements.size(); ++j)
                    {
                        const auto& _node = source.m_elements[j];
                        if (source.Get(_node.m_type) == "panel" && source.Get(_node.m_id) == _name.substr(5))
                        {
                            return { Action::ShowPanel, { j } };
                        }
                    }
                }
                throw std::runtime_error("Unknown menu command: " + _name);
            }
            throw std::runtime_error("Expected command string on menuitem");
        }

        bool Inside(Rect bounds, si4 x, si4 y)
        {
            return x >= bounds.m_x && y >= bounds.m_y && x < bounds.m_x + bounds.m_width &&
                   y < bounds.m_y + bounds.m_height;
        }
    }

    MenuBar::MenuBar(const Definition& source, Tree& tree)
    {
        for (ui4 i = 0; i < source.m_elements.size(); ++i)
        {
            const auto& _node = source.m_elements[i];
            const auto& _type = source.Get(_node.m_type);
            if (_type == "menu")
            {
                m_menus.push_back({ { i }, {} });
            }
            else if (_type == "menuitem")
            {
                if (m_menus.empty() || m_menus.back().m_index != _node.m_parent || !_node.m_text.m_value)
                {
                    throw std::runtime_error("Expected titled menuitem under menu");
                }
                auto& _items = m_menus.back().m_items;
                _items.push_back({ { i }, _node.m_text, ResolveCommand(source, _node) });
                // NOTE: Popups are painted last and do not participate in normal hit testing.
                tree.Resolve(tree.Handle({ i }))->m_placement = Rect{};
            }
        }
    }

    void MenuBar::Arrange(Tree& tree, Rect bounds, bool undo, bool redo)
    {
        const auto _width = std::min(222, bounds.m_width);
        for (auto& menu : m_menus)
        {
            const auto _header = tree.Bounds(menu.m_index);
            auto _y = _header.m_y + _header.m_height;
            const auto _x = std::min(_header.m_x, bounds.m_x + bounds.m_width - _width);
            for (auto& item : menu.m_items)
            {
                item.m_bounds = { _x, _y, _width, 28 };
                _y += 28;
                item.m_enabled = tree.Resolve(tree.Handle(item.m_index))->m_style.m_enabled &&
                                 (item.m_command.m_action != Action::Undo || undo) &&
                                 (item.m_command.m_action != Action::Redo || redo);
            }
        }
    }

    MenuBar::Menu* MenuBar::Current()
    {
        for (auto& menu : m_menus)
        {
            if (menu.m_index == m_open)
            {
                return &menu;
            }
        }
        return nullptr;
    }

    bool MenuBar::HeaderAt(const Tree& tree, si4 x, si4 y) const
    {
        return std::any_of(m_menus.begin(), m_menus.end(),
                           [&](const Menu& menu) { return Inside(tree.Bounds(menu.m_index), x, y); });
    }

    bool MenuBar::Open() const
    {
        return m_open != Index{};
    }

    void MenuBar::Close(Tree& tree)
    {
        if (Open())
        {
            tree.Resolve(tree.Handle(m_open))->m_selected = false;
        }
        m_open = {};
        m_hover = {};
    }

    bool MenuBar::Press(Tree& tree, si4 x, si4 y, Command& command)
    {
        if (auto* _menu = Current())
        {
            for (const auto& item : _menu->m_items)
            {
                if (Inside(item.m_bounds, x, y))
                {
                    if (item.m_enabled)
                    {
                        command = item.m_command;
                        Close(tree);
                    }
                    return true;
                }
            }
        }
        const auto _previous = m_open;
        Close(tree);
        for (const auto& menu : m_menus)
        {
            if (Inside(tree.Bounds(menu.m_index), x, y))
            {
                if (_previous != menu.m_index)
                {
                    m_open = menu.m_index;
                    tree.Resolve(tree.Handle(m_open))->m_selected = true;
                }
                return true;
            }
        }
        return _previous != Index{};
    }

    void MenuBar::Move(Tree& tree, si4 x, si4 y)
    {
        if (!Open())
        {
            return;
        }
        for (const auto& menu : m_menus)
        {
            if (menu.m_index != m_open && Inside(tree.Bounds(menu.m_index), x, y))
            {
                Command _unused;
                Press(tree, x, y, _unused);
                return;
            }
        }
        m_hover = {};
        for (const auto& item : Current()->m_items)
        {
            if (item.m_enabled && Inside(item.m_bounds, x, y))
            {
                m_hover = item.m_index;
            }
        }
    }

    void MenuBar::Navigate(Tree& tree, si4 horizontal, si4 vertical)
    {
        if (m_menus.empty())
        {
            return;
        }
        if (!Open() || horizontal)
        {
            const auto _count = static_cast<si4>(m_menus.size());
            const auto _index = Open() ? static_cast<si4>(Current() - m_menus.data()) : 0;
            Close(tree);
            m_open = m_menus[(_index + horizontal + _count) % _count].m_index;
            tree.Resolve(tree.Handle(m_open))->m_selected = true;
            vertical = 1;
        }
        const auto& _items = Current()->m_items;
        const auto _count = static_cast<si4>(_items.size());
        si4 _index = vertical < 0 ? 0 : -1;
        for (si4 i = 0; i < _count; ++i)
        {
            if (_items[i].m_index == m_hover)
            {
                _index = i;
                break;
            }
        }
        for (si4 i = 0; i < _count; ++i)
        {
            _index = (_index + vertical + _count) % _count;
            if (_items[_index].m_enabled)
            {
                m_hover = _items[_index].m_index;
                break;
            }
        }
    }

    Command MenuBar::Accept(Tree& tree)
    {
        if (const auto* _menu = Current())
        {
            for (const auto& item : _menu->m_items)
            {
                if (item.m_index == m_hover && item.m_enabled)
                {
                    Close(tree);
                    return item.m_command;
                }
            }
        }
        return {};
    }

    void MenuBar::Emit(DrawCommandBuffer& buffer) const
    {
        for (const auto& menu : m_menus)
        {
            if (menu.m_index != m_open)
            {
                continue;
            }
            for (const auto& item : menu.m_items)
            {
                const auto _bg = item.m_index == m_hover ? Color32{ 36, 88, 100, 255 } : Color32{ 49, 55, 65, 255 };
                const auto _fg = item.m_enabled ? Color32{ 236, 241, 248, 255 } : Color32{ 132, 139, 150, 255 };
                buffer.m_commands.emplace_back(DrawRectangle{ item.m_bounds, _bg });
                buffer.m_commands.emplace_back(TextCommand{ item.m_bounds, _fg, item.m_title });
            }
        }
    }
}
