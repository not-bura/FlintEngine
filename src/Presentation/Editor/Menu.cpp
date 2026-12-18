#include "Menu.h"
#include <algorithm>
#include <stdexcept>

namespace FlintEngine::Editor
{
    using namespace UI;
    namespace
    {
        Command ResolveCommand(const Definition& source, const Element& item, UTF8Text& id)
        {
            for (ui4 i = 0; i < item.propertyCount; ++i)
            {
                const auto& _property = source.properties[item.propertyStart + i];
                if (source.Get(_property.name) != "command")
                {
                    continue;
                }
                const auto* _id = std::get_if<StringId>(&_property.value);
                if (!_id)
                {
                    break;
                }
                const auto& _name = source.Get(*_id);
                id = source.strings.at(_id->value);
                if (_name == "shortcuts")
                {
                    return { Action::EditShortcuts };
                }
                if (_name == "new-project")
                {
                    return { Action::NewProject };
                }
                if (_name == "open-project")
                {
                    return { Action::OpenProject };
                }
                if (_name == "save-project")
                {
                    return { Action::SaveProject };
                }
                if (_name == "save-as")
                {
                    return { Action::SaveAs };
                }
                if (_name == "close-project")
                {
                    return { Action::CloseProject };
                }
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
                if (_name == "window-list")
                {
                    return { Action::WindowList };
                }
                if (_name == "window-add")
                {
                    return { Action::WindowAdd };
                }
                if (_name == "window-delete")
                {
                    return { Action::WindowDelete };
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
                    for (ui4 j = 0; j < source.elements.size(); ++j)
                    {
                        const auto& _node = source.elements[j];
                        if (source.Get(_node.type) == "panel" && source.Get(_node.id) == _name.substr(5))
                        {
                            return { Action::ShowPanel, { j } };
                        }
                    }
                }
                throw std::runtime_error("Unknown menu command: " + std::string(_name));
            }
            throw std::runtime_error("Expected command string on menuitem");
        }

        bool IsBranch(Action action)
        {
            return action == Action::WindowList || action == Action::WindowAdd || action == Action::WindowDelete;
        }

        bool Inside(Rect bounds, si4 x, si4 y)
        {
            return x >= bounds.x && y >= bounds.y && x < bounds.x + bounds.width && y < bounds.y + bounds.height;
        }
    }

    MenuBar::MenuBar(const Definition& source, Tree& tree)
    {
        for (ui4 i = 0; i < source.elements.size(); ++i)
        {
            const auto& _node = source.elements[i];
            const auto& _type = source.Get(_node.type);
            if (_type == "menu")
            {
                m_menus.push_back({ { i }, {} });
            }
            else if (_type == "menuitem")
            {
                if (m_menus.empty() || m_menus.back().index != _node.parent || !_node.text.value)
                {
                    throw std::runtime_error("Expected titled menuitem under menu");
                }
                auto& _items = m_menus.back().items;
                UTF8Text _id;
                const auto _command = ResolveCommand(source, _node, _id);
                _items.push_back({ { i }, _node.text, _command, std::move(_id) });
                // NOTE: Popup items belong to a separate window.
                tree.Resolve(tree.Handle({ i }))->placement = Rect{};
            }
            else if (_type == "panel" && _node.id.value && _node.text.value)
            {
                m_panelKeys.push_back({ { i },
                                        _node.text,
                                        { Action::ShowPanel, { i } },
                                        UTF8Text("show-" + std::string(source.Get(_node.id))) });
            }
        }
        // NOTE: Preserve existing show-* shortcut bindings when panels move into the dynamic Window menu.
        std::erase_if(m_panelKeys,
                      [&](const MenuItem& panel)
                      {
                          return std::ranges::any_of(
                              m_menus, [&](const Menu& menu)
                              { return std::ranges::find(menu.items, panel.id, &MenuItem::id) != menu.items.end(); });
                      });
    }

    void MenuBar::Arrange(Tree& tree, Rect bounds, bool undo, bool redo)
    {
        m_itemHeight = tree.StyleOf("popupItem").PixelHeight(ItemHeight);
        const auto _width = std::min(278, bounds.width);
        for (auto& menu : m_menus)
        {
            const auto _header = tree.Bounds(menu.index);
            auto _y = _header.y + _header.height;
            const auto _x = std::min(_header.x, bounds.x + bounds.width - _width);
            for (auto& item : menu.items)
            {
                item.bounds = { _x, _y, _width, m_itemHeight };
                _y += m_itemHeight;
                item.enabled = tree.Resolve(tree.Handle(item.index))->style.enabled &&
                               (item.command.action != Action::Undo || undo) &&
                               (item.command.action != Action::Redo || redo);
            }
        }
    }

    MenuBar::Menu* MenuBar::Current()
    {
        for (auto& menu : m_menus)
        {
            if (menu.index == m_open)
            {
                return &menu;
            }
        }
        return nullptr;
    }

    bool MenuBar::HeaderAt(const Tree& tree, si4 x, si4 y) const
    {
        return std::any_of(m_menus.begin(), m_menus.end(),
                           [&](const Menu& menu) { return Inside(tree.Bounds(menu.index), x, y); });
    }

    bool MenuBar::Open() const
    {
        return m_open != Index{};
    }

    void MenuBar::Close(Tree& tree)
    {
        if (Open())
        {
            tree.Resolve(tree.Handle(m_open))->selected = false;
        }
        m_open = {};
        m_hover = {};
    }

    bool MenuBar::Press(Tree& tree, si4 x, si4 y, Command& command)
    {
        if (auto* _menu = Current())
        {
            for (const auto& item : _menu->items)
            {
                if (Inside(item.bounds, x, y))
                {
                    if (item.enabled)
                    {
                        if (IsBranch(item.command.action))
                        {
                            m_hover = item.index;
                            return true;
                        }
                        command = item.command;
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
            if (Inside(tree.Bounds(menu.index), x, y))
            {
                if (_previous != menu.index)
                {
                    m_open = menu.index;
                    tree.Resolve(tree.Handle(m_open))->selected = true;
                }
                return true;
            }
        }
        return _previous != Index{};
    }

    bool MenuBar::Move(Tree& tree, si4 x, si4 y)
    {
        if (!Open())
        {
            return false;
        }
        for (const auto& menu : m_menus)
        {
            if (menu.index != m_open && Inside(tree.Bounds(menu.index), x, y))
            {
                Command _unused;
                Press(tree, x, y, _unused);
                return true;
            }
        }
        const auto _previous = m_hover;
        m_hover = {};
        for (const auto& item : Current()->items)
        {
            if (item.enabled && Inside(item.bounds, x, y))
            {
                m_hover = item.index;
            }
        }
        return _previous != m_hover;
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
            m_open = m_menus[(_index + horizontal + _count) % _count].index;
            tree.Resolve(tree.Handle(m_open))->selected = true;
            vertical = 1;
        }
        const auto& _items = Current()->items;
        const auto _count = static_cast<si4>(_items.size());
        si4 _index = vertical < 0 ? 0 : -1;
        for (si4 i = 0; i < _count; ++i)
        {
            if (_items[i].index == m_hover)
            {
                _index = i;
                break;
            }
        }
        for (si4 i = 0; i < _count; ++i)
        {
            _index = (_index + vertical + _count) % _count;
            if (_items[_index].enabled)
            {
                m_hover = _items[_index].index;
                break;
            }
        }
    }

    Command MenuBar::Accept(Tree& tree)
    {
        if (const auto* _menu = Current())
        {
            for (const auto& item : _menu->items)
            {
                if (item.index == m_hover && item.enabled)
                {
                    Close(tree);
                    return item.command;
                }
            }
        }
        return {};
    }

    Rect MenuBar::ActiveHeader(const Tree& tree) const
    {
        return Open() ? tree.Bounds(m_open) : Rect{};
    }

    Action MenuBar::Branch(Rect& bounds)
    {
        if (auto* _menu = Current())
        {
            for (const auto& item : _menu->items)
            {
                if (item.index == m_hover && IsBranch(item.command.action))
                {
                    bounds = item.bounds;
                    return item.command.action;
                }
            }
        }
        return Action::None;
    }

    Rect MenuBar::PopupBounds()
    {
        const auto* _menu = Current();
        if (!_menu || _menu->items.empty())
        {
            return {};
        }
        auto _rect = _menu->items.front().bounds;
        _rect.height = static_cast<si4>(_menu->items.size()) * m_itemHeight;
        return _rect;
    }

    void MenuBar::PositionPopup(si4 x, si4 y)
    {
        if (auto* _menu = Current())
        {
            for (auto& item : _menu->items)
            {
                item.bounds.x = x;
                item.bounds.y = y;
                y += m_itemHeight;
            }
        }
    }

    std::vector<MenuBar::Entry> MenuBar::Entries(const Definition& source) const
    {
        std::vector<Entry> _entries;
        for (const auto& menu : m_menus)
        {
            for (const auto& item : menu.items)
            {
                if (!IsBranch(item.command.action))
                {
                    _entries.push_back({ item.id, source.strings.at(item.title.value) });
                }
            }
        }
        for (const auto& panel : m_panelKeys)
        {
            _entries.push_back({ panel.id, source.strings.at(panel.title.value) });
        }
        return _entries;
    }

    Command MenuBar::Lookup(const Shortcuts& shortcuts, const UTF8Text& key) const
    {
        for (const auto& menu : m_menus)
        {
            for (const auto& item : menu.items)
            {
                const auto _keys = shortcuts.ActiveKeys(item.id);
                if (!IsBranch(item.command.action) && item.enabled && std::ranges::find(_keys, key) != _keys.end())
                {
                    return item.command;
                }
            }
        }
        for (const auto& panel : m_panelKeys)
        {
            const auto _keys = shortcuts.ActiveKeys(panel.id);
            if (std::ranges::find(_keys, key) != _keys.end())
            {
                return panel.command;
            }
        }
        return {};
    }

    static Style PopupStyle(const Tree& tree, bool enabled)
    {
        auto _style = tree.StyleOf("popupItem");
        if (!enabled)
        {
            _style.color = tree.StyleOf("popupDisabled").color;
        }
        return _style;
    }

    void TabMenu::Open(const Tree& tree, Rect work, si4 x, si4 y, std::vector<UTF8Text> names, bool close, bool fold,
                       si4 position, si4 count, std::vector<UTF8Text> list)
    {
        m_row = m_child = -1;
        m_names = std::move(names);
        m_list = std::move(list);
        m_work = work;
        m_offset = 0;
        m_rows.clear();
        if (close)
        {
            m_rows.push_back({ UTF8Text("Close"), 1 });
        }
        if (fold)
        {
            m_rows.push_back({ UTF8Text("Disable Accordion"), DisableFold });
        }
        if (position > 1)
        {
            m_rows.push_back({ UTF8Text("Move to First"), MoveFirst });
        }
        if (position > 0)
        {
            m_rows.push_back({ UTF8Text("Move Left"), MoveLeft });
        }
        if (position >= 0 && position + 1 < count)
        {
            m_rows.push_back({ UTF8Text("Move Right"), MoveRight });
        }
        if (position >= 0 && position + 2 < count)
        {
            m_rows.push_back({ UTF8Text("Move to Last"), MoveLast });
        }
        if (m_list.size() > 1)
        {
            m_rows.push_back({ UTF8Text("List"), List });
        }
        if (!m_names.empty())
        {
            m_rows.push_back({ UTF8Text("Add"), 0 });
        }
        m_height = std::max(1, tree.StyleOf("popupItem").PixelHeight(MenuBar::ItemHeight));
        const auto _width = std::min(190, work.width / 2);
        const auto _right = work.x + work.width;
        const auto _bottom = work.y + work.height;
        const auto _rootHeight = static_cast<si4>(m_rows.size()) * m_height;
        root = { std::clamp(x, work.x, _right - _width), std::clamp(y, work.y, std::max(work.y, _bottom - _rootHeight)),
                 _width, _rootHeight };
        const auto _left = root.x + 2 * _width <= _right ? root.x + _width : root.x - _width;
        submenu = { std::max(work.x, _left), root.y, _width, 0 };
    }

    const std::vector<UTF8Text>& TabMenu::Children() const
    {
        return Listing() ? m_list : m_names;
    }

    void TabMenu::FocusRow(si4 row)
    {
        if (row == m_row)
        {
            return;
        }
        m_row = row;
        m_offset = 0;
        const auto _count = std::min(static_cast<si4>(Children().size()), std::max(1, m_work.height / m_height));
        submenu.height = _count * m_height;
        submenu.y = std::clamp(root.y + row * m_height, m_work.y,
                               std::max(m_work.y, m_work.y + m_work.height - submenu.height));
    }

    void TabMenu::OpenChild(const Tree& tree, Rect work, Rect parent, std::vector<UTF8Text> names)
    {
        Open(tree, work, parent.x, parent.y, std::move(names), false);
        root = parent;
        submenu.x = parent.x + parent.width + submenu.width <= work.x + work.width
                        ? parent.x + parent.width
                        : std::max(work.x, parent.x - submenu.width);
        FocusRow(0);
    }

    void TabMenu::Scroll(si4 delta)
    {
        if (Expanded())
        {
            const auto _limit = static_cast<si4>(Children().size()) - submenu.height / m_height;
            m_offset = std::clamp(m_offset + delta, 0, _limit);
        }
    }

    bool TabMenu::Move(si4 x, si4 y)
    {
        m_child = -1;
        if (Expanded() && Inside(submenu, x, y))
        {
            m_child = m_offset + (y - submenu.y) / m_height;
            return true;
        }
        if (Inside(root, x, y))
        {
            FocusRow((y - root.y) / m_height);
            return true;
        }
        return false;
    }

    void TabMenu::Navigate(si4 horizontal, si4 vertical)
    {
        if (horizontal < 0)
        {
            m_child = -1;
        }
        else if (horizontal > 0 && Expanded())
        {
            m_child = m_offset;
        }
        else if (vertical && m_child >= 0)
        {
            const auto _count = static_cast<si4>(Children().size());
            m_child = (m_child + _count + vertical) % _count;
            m_offset = std::clamp(m_offset, m_child - submenu.height / m_height + 1, m_child);
        }
        else if (vertical && !m_rows.empty())
        {
            const auto _count = static_cast<si4>(m_rows.size());
            FocusRow(m_row < 0 ? (vertical > 0 ? 0 : _count - 1) : (m_row + vertical + _count) % _count);
        }
    }

    si4 TabMenu::Choice() const
    {
        if (m_child >= 0)
        {
            return m_child + 2;
        }
        return m_row < 0 || Expanded() ? 0 : m_rows[m_row].command;
    }

    void TabMenu::Emit(DrawCommandBuffer& buffer, const Tree& tree, bool child) const
    {
        buffer.commands.clear();
        const auto _width = child ? submenu.width : root.width;
        const auto _count = child ? submenu.height / m_height : static_cast<si4>(m_rows.size());
        for (si4 i = 0; i < _count; ++i)
        {
            const auto _style = PopupStyle(tree, true);
            const bool _hover = child ? i + m_offset == m_child : i == m_row;
            const auto& _label = child ? Children()[i + m_offset] : m_rows[i].label;
            const Rect _row{ 0, i * m_height, _width, m_height };
            buffer.Add(_row, _style, std::make_shared<const UTF8Text>(_label), _hover);
            if (!child && (m_rows[i].command == 0 || m_rows[i].command == List))
            {
                buffer.Add({ _width - 32, _row.y, 32, m_height }, _style, std::make_shared<const UTF8Text>("▶"),
                           _hover);
            }
        }
        if (child && static_cast<si4>(Children().size()) > _count)
        {
            const auto _total = static_cast<si4>(Children().size());
            const auto _height = std::max(8, submenu.height * _count / _total);
            const auto _y = (submenu.height - _height) * m_offset / (_total - _count);
            buffer.Add({ _width - 3, _y, 3, _height }, tree.StyleOf("dockAccent"));
        }
    }

    void MenuBar::EmitPopup(DrawCommandBuffer& buffer, const Tree& tree, const Shortcuts& shortcuts)
    {
        buffer.commands.clear();
        const auto* _menu = Current();
        if (!_menu)
        {
            return;
        }
        si4 _y = 0;
        for (const auto& item : _menu->items)
        {
            const Rect _row{ 0, _y, item.bounds.width, m_itemHeight };
            const auto _style = PopupStyle(tree, item.enabled);
            const bool _hover = item.index == m_hover;
            auto _label = _row;
            const auto _keys = shortcuts.ActiveKeys(item.id);
            if (IsBranch(item.command.action))
            {
                _label.width -= 36;
                buffer.Add({ _label.width, _y, 36, m_itemHeight }, _style, std::make_shared<const UTF8Text>("▶"),
                           _hover);
            }
            else if (!_keys.empty())
            {
                _label.width /= 2;
                const Rect _key{ _label.width, _y, _row.width - _label.width, m_itemHeight };
                auto _hint = std::string(_keys.front().View());
                if (_keys.size() > 1)
                {
                    _hint += "  +" + std::to_string(_keys.size() - 1);
                }
                buffer.Add(_key, _style, std::make_shared<const UTF8Text>(std::move(_hint)), _hover);
            }
            buffer.Add(_label, _style, item.title, _hover);
            _y += m_itemHeight;
        }
    }
}
