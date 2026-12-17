#include "Docking.h"
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace FlintEngine::Editor
{
    using namespace UI;
    namespace
    {
        bool Contains(Rect rect, si4 x, si4 y)
        {
            return x >= rect.x && y >= rect.y && x < rect.x + rect.width && y < rect.y + rect.height;
        }

        std::vector<Index> Children(const Definition& source, Index parent)
        {
            std::vector<Index> _children;
            for (ui4 i = parent.value + 1; i < source.elements.size(); ++i)
            {
                if (source.elements[i].parent == parent)
                {
                    _children.push_back({ i });
                }
            }
            return _children;
        }
    }

    Docking::Docking(const Definition& source, Tree& tree)
    {
        for (ui4 i = 0; i < source.elements.size(); ++i)
        {
            if (source.Get(source.elements[i].type) != "dock")
            {
                continue;
            }
            const auto _children = Children(source, { i });
            if (m_host != Index{} || _children.size() != 1)
            {
                throw std::runtime_error("Expected one dock with one root");
            }
            m_host = { i };
            m_root = Build(source, tree, _children.front(), 0);
            m_initial = m_root;
        }
    }

    Docking::Node Docking::Build(const Definition& source, Tree& tree, Index index, ui4 depth)
    {
        if (depth > 64)
        {
            throw std::runtime_error("Dock nesting too deep");
        }
        const auto& _element = source.elements[index.value];
        const auto& _type = source.Get(_element.type);
        const auto _children = Children(source, index);
        tree.Resolve(tree.Handle(index))->placement = Rect{};
        Node _node;
        if (_type == "tabs" && !_children.empty())
        {
            for (auto child : _children)
            {
                const auto& _panel = source.elements[child.value];
                if (source.Get(_panel.type) != "panel" || source.Get(_panel.id).empty() ||
                    source.Get(_panel.text).empty())
                {
                    throw std::runtime_error("Expected panel with ID and title");
                }
                tree.Resolve(tree.Handle(child))->text = StringId{};
            }
            _node.tabs = _children;
            m_panels.insert(m_panels.end(), _children.begin(), _children.end());
            _node.active = _children.front();
            return _node;
        }
        if ((_type != "horizontal" && _type != "vertical") || _children.size() != 2)
        {
            throw std::runtime_error("Expected two split children or nonempty tabs");
        }
        _node.horizontal = _type == "horizontal";
        for (ui4 i = 0; i < _element.propertyCount; ++i)
        {
            const auto& _prop = source.properties[_element.propertyStart + i];
            if (source.Get(_prop.name) == "ratio")
            {
                const auto* _ratio = std::get_if<sf4>(&_prop.value);
                if (!_ratio || *_ratio <= 0 || *_ratio >= 1)
                {
                    throw std::runtime_error("Expected ratio between 0 and 1");
                }
                _node.ratio = *_ratio;
            }
        }
        for (auto child : _children)
        {
            _node.children.push_back(Build(source, tree, child, depth + 1));
        }
        return _node;
    }

    bool Docking::Detached(Index panel) const
    {
        return std::find(m_detached.begin(), m_detached.end(), panel) != m_detached.end();
    }

    // NOTE: Keep the original split and tab order while a floating panel is away.
    si4 Docking::Measure(Node& node)
    {
        node.bounds = {};
        node.visible = 0;
        for (auto& child : node.children)
        {
            node.visible += Measure(child);
        }
        for (auto panel : node.tabs)
        {
            if (!Detached(panel))
            {
                ++node.visible;
                if (Detached(node.active))
                {
                    node.active = panel;
                }
            }
        }
        return node.visible;
    }

    void Docking::Arrange(Tree& tree, Rect bounds)
    {
        for (auto panel : m_detached)
        {
            tree.Resolve(tree.Handle(panel))->placement = Rect{};
        }
        tree.Arrange(m_floating ? Rect{} : bounds);
        if (m_host == Index{})
        {
            return;
        }
        m_headers.clear();
        m_dividers.clear();
        Measure(m_root);
        Place(m_root, m_floating ? bounds : tree.Bounds(m_host), tree);
        tree.Arrange(m_floating ? Rect{} : bounds);
    }

    void Docking::Place(Node& node, Rect bounds, Tree& tree)
    {
        node.bounds = bounds;
        if (!node.visible)
        {
            return;
        }
        if (node.children.empty())
        {
            const bool _floating = m_floating && bounds.y == 0;
            const auto _height = std::min(_floating ? FloatingHeaderHeight : 29, bounds.height);
            const auto _inset = _floating ? std::min(FloatingInset, _height) : 0;
            const auto _available =
                _floating ? std::min(bounds.width, m_root.bounds.width - bounds.x - 3 * CaptionButtonWidth - 42)
                          : bounds.width;
            const auto _width =
                std::min(_floating ? FloatingTabWidth : 112, std::max(0, _available - _inset) / node.visible);
            auto _x = bounds.x + _inset;
            for (auto panel : node.tabs)
            {
                if (Detached(panel))
                {
                    continue;
                }
                const bool _active = panel == node.active;
                m_headers.push_back({ panel, { _x, bounds.y + _inset, _width, _height - _inset }, _active });
                _x += _width;
                tree.Resolve(tree.Handle(panel))->placement =
                    _active ? Rect{ bounds.x, bounds.y + _height, bounds.width, bounds.height - _height } : Rect{};
            }
            return;
        }
        if (!node.children[0].visible || !node.children[1].visible)
        {
            Place(node.children[node.children[0].visible ? 0 : 1], bounds, tree);
            return;
        }
        const bool _row = node.horizontal;
        auto _left = bounds;
        auto _right = bounds;
        auto& _bar = node.divider;
        _bar = bounds;
        const auto _total = _row ? bounds.width : bounds.height;
        const auto _gap = std::min(5, _total);
        const auto _space = _total - _gap;
        const auto _min = std::min(_row ? 110 : 60, _space / 2);
        const auto _rightMin = m_floating && _row && bounds.y == 0 && bounds.x + bounds.width == m_root.bounds.width
                                   ? std::min(_space - _min, 3 * CaptionButtonWidth + 110)
                                   : _min;
        const auto _first = std::clamp(static_cast<si4>(_space * node.ratio), _min, _space - _rightMin);
        (_row ? _left.width : _left.height) = _first;
        (_row ? _bar.x : _bar.y) += _first;
        (_row ? _bar.width : _bar.height) = _gap;
        (_row ? _right.x : _right.y) += _first + _gap;
        (_row ? _right.width : _right.height) = _space - _first;
        m_dividers.push_back(_bar);
        Place(node.children[0], _left, tree);
        Place(node.children[1], _right, tree);
    }

    Docking::Node* Docking::Find(Node& node, Index panel)
    {
        if (std::find(node.tabs.begin(), node.tabs.end(), panel) != node.tabs.end())
        {
            return &node;
        }
        for (auto& child : node.children)
        {
            if (auto* _hit = Find(child, panel))
            {
                return _hit;
            }
        }
        return nullptr;
    }

    Docking::Node* Docking::At(Node& node, si4 x, si4 y)
    {
        if (!Contains(node.bounds, x, y))
        {
            return nullptr;
        }
        for (auto& child : node.children)
        {
            if (auto* _hit = At(child, x, y))
            {
                return _hit;
            }
        }
        return &node;
    }

    std::vector<Index> Docking::Panels() const
    {
        auto _visible = m_panels;
        std::erase_if(_visible, [&](Index panel) { return Detached(panel); });
        return _visible;
    }

    bool Docking::TabAt(si4 x, si4 y) const
    {
        return std::any_of(m_headers.begin(), m_headers.end(),
                           [&](const Tab& tab) { return Contains(tab.bounds, x, y); });
    }

    Rect Docking::Tab::CloseBounds() const
    {
        const auto _side = std::min({ 18, bounds.height, bounds.width / 2 });
        if (_side < 10)
        {
            return {};
        }
        return { bounds.x + bounds.width - _side - 4, bounds.y + (bounds.height - _side) / 2, _side, _side };
    }

    Index Docking::CloseAt(si4 x, si4 y) const
    {
        for (const auto& tab : m_headers)
        {
            if (Contains(tab.CloseBounds(), x, y))
            {
                return tab.panel;
            }
        }
        return {};
    }

    bool Docking::HoverClose(Index panel)
    {
        const bool _changed = m_closeHover != panel;
        m_closeHover = panel;
        return _changed;
    }

    bool Docking::Select(Index panel)
    {
        if (Detached(panel))
        {
            return false;
        }
        if (auto* _group = Find(m_root, panel))
        {
            _group->active = panel;
            return true;
        }
        return false;
    }

    bool Docking::Begin(si4 x, si4 y)
    {
        auto* _node = At(m_root, x, y);
        if (!_node || !_node->visible)
        {
            return false;
        }
        m_x = x;
        m_y = y;
        if (!_node->children.empty())
        {
            m_resize = _node;
            m_original = _node->ratio;
            return true;
        }
        for (const auto& tab : m_headers)
        {
            if (Contains(tab.bounds, x, y) && !Contains(tab.CloseBounds(), x, y))
            {
                m_drag = tab.panel;
                return true;
            }
        }
        return false;
    }

    std::optional<bool> Docking::HorizontalDivider(si4 x, si4 y)
    {
        const auto* _node = m_resize ? m_resize : At(m_root, x, y);
        if (_node && _node->visible && !_node->children.empty())
        {
            return _node->horizontal;
        }
        return std::nullopt;
    }

    Index Docking::Dragged() const
    {
        return m_drag;
    }

    bool Docking::Detach(Index panel)
    {
        if (Busy() || Detached(panel) || !Find(m_root, panel))
        {
            return false;
        }
        m_detached.push_back(panel);
        if (m_floating)
        {
            Remove(m_root, panel);
        }
        return true;
    }

    void Docking::Isolate(Index panel)
    {
        if (!Find(m_initial, panel))
        {
            throw std::invalid_argument("Unknown floating panel");
        }
        End(true);
        m_floating = true;
        m_detached = m_panels;
        std::erase(m_detached, panel);
        m_root = {};
        m_root.tabs.push_back(panel);
        m_root.active = panel;
    }

    bool Docking::BeginReturn(Index panel)
    {
        if (Busy() || !Detached(panel))
        {
            return false;
        }
        m_drag = panel;
        m_x = m_y = -10;
        return true;
    }

    bool Docking::HasDrop() const
    {
        return m_drop.has_value();
    }

    void Docking::Restore(Index panel)
    {
        if (!std::erase(m_detached, panel))
        {
            return;
        }
        End(true);
        Select(panel);
    }

    void Docking::Move(si4 x, si4 y)
    {
        if (m_resize)
        {
            const auto& _b = m_resize->bounds;
            const bool _row = m_resize->horizontal;
            const auto _length = std::max(1, (_row ? _b.width : _b.height) - 5);
            const auto _delta = _row ? x - m_x : y - m_y;
            m_resize->ratio = std::clamp(m_original + static_cast<sf4>(_delta) / _length, 0.f, 1.f);
            return;
        }
        m_drop.reset();
        if (m_drag == Index{} || (std::abs(x - m_x) < 5 && std::abs(y - m_y) < 5))
        {
            return;
        }
        auto* _group = At(m_root, x, y);
        if (_group && !_group->visible)
        {
            m_drop = Drop{ {}, Zone::Center, _group->bounds };
            return;
        }
        if (!_group || !_group->children.empty())
        {
            return;
        }
        auto _b = _group->bounds;
        auto _target = _group->active;
        auto _zone = Zone::Center;
        const auto _dx = static_cast<sf4>(x - _b.x) / _b.width;
        const auto _header = m_floating && _b.y == 0 ? FloatingHeaderHeight : 29;
        if (y >= _b.y + _header)
        {
            const auto _dy = static_cast<sf4>(y - _b.y - _header) / (_b.height - _header);
            if (_dx < 0.23f || _dx > 0.77f)
            {
                _b.width /= 2;
                _zone = _dx < 0.5f ? Zone::Left : Zone::Right;
                if (_zone == Zone::Right)
                {
                    _b.x += _b.width;
                }
            }
            else if (_dy < 0.3f || _dy > 0.75f)
            {
                _b.height /= 2;
                _zone = _dy < 0.5f ? Zone::Top : Zone::Bottom;
                if (_zone == Zone::Bottom)
                {
                    _b.y += _b.height;
                }
            }
        }
        if (_target == m_drag)
        {
            if (_group->tabs.size() == 1)
            {
                return;
            }
            _target = _group->tabs.front() == m_drag ? _group->tabs.back() : _group->tabs.front();
        }
        m_drop = Drop{ _target, _zone, _b };
    }

    bool Docking::Remove(Node& node, Index panel)
    {
        if (node.children.empty())
        {
            std::erase(node.tabs, panel);
            if (node.tabs.empty())
            {
                return true;
            }
            if (node.active == panel)
            {
                node.active = node.tabs.front();
            }
            return false;
        }
        for (ui4 i = 0; i < 2; ++i)
        {
            if (Remove(node.children[i], panel))
            {
                Node _survivor = std::move(node.children[1 - i]);
                node = std::move(_survivor);
                break;
            }
        }
        return false;
    }

    void Docking::Commit()
    {
        if (m_drop->target == Index{})
        {
            Restore(m_drag);
            return;
        }
        std::erase(m_detached, m_drag);
        Remove(m_root, m_drag);
        auto& _target = *Find(m_root, m_drop->target);
        const auto _zone = m_drop->zone;
        if (_zone == Zone::Center)
        {
            _target.tabs.push_back(m_drag);
            _target.active = m_drag;
            return;
        }
        Node _split;
        _split.horizontal = _zone == Zone::Left || _zone == Zone::Right;
        _split.children.resize(2);
        const ui4 _side = _zone == Zone::Left || _zone == Zone::Top ? 0 : 1;
        _split.children[_side].tabs.push_back(m_drag);
        _split.children[_side].active = m_drag;
        _split.children[1 - _side] = std::move(_target);
        _target = std::move(_split);
    }

    bool Docking::Busy() const
    {
        return m_resize || m_drag != Index{};
    }

    void Docking::End(bool cancel)
    {
        if (m_resize && cancel)
        {
            m_resize->ratio = m_original;
        }
        if (!cancel && m_drop)
        {
            Commit();
        }
        else if (!cancel && m_drag != Index{})
        {
            Select(m_drag);
        }
        m_drag = {};
        m_resize = nullptr;
        m_drop.reset();
    }

    void Docking::Reset()
    {
        End(true);
        m_closeHover = {};
        m_detached.clear();
        m_floating = false;
        m_root = m_initial;
    }

    void Docking::Emit(DrawCommandBuffer& buffer, const Tree& tree) const
    {
        const auto _accent = tree.StyleOf("dockAccent").background;
        if (m_floating)
        {
            auto _header = m_root.bounds;
            _header.height = std::min(_header.height, FloatingHeaderHeight);
            buffer.Add(_header, tree.StyleOf("menubar"));
        }
        for (const auto& bar : m_dividers)
        {
            buffer.commands.emplace_back(DrawRectangle{ bar, { 15, 18, 23, 255 } });
        }
        for (const auto& tab : m_headers)
        {
            auto _r = tab.bounds;
            const auto& _tab = tree.StyleOf(tab.active ? "dockTabActive" : "dockTab");
            buffer.Add(_r, _tab);
            const auto _close = tab.CloseBounds();
            auto _label = _r;
            if (_close.width)
            {
                _label.width = _close.x - _r.x;
                const bool _hover = tab.panel == m_closeHover;
                if (_hover)
                {
                    buffer.commands.emplace_back(DrawRectangle{ _close, { 82, 96, 111, 255 } });
                }
                const auto _ink = _hover ? Color32{ 255, 255, 255, 255 } : Color32{ 166, 178, 193, 255 };
                const auto _x = _close.x + _close.width / 2;
                const auto _y = _close.y + _close.height / 2;
                for (si4 i = -3; i <= 3; ++i)
                {
                    buffer.commands.emplace_back(DrawRectangle{ { _x + i, _y + i, 1, 1 }, _ink });
                    buffer.commands.emplace_back(DrawRectangle{ { _x + i, _y - i, 1, 1 }, _ink });
                }
            }
            buffer.commands.emplace_back(
                TextCommand{ _label, _tab.color, buffer.source->elements[tab.panel.value].text });
            if (tab.active && _r.height >= 2)
            {
                _r.height = 2;
                buffer.commands.emplace_back(DrawRectangle{ _r, _accent });
            }
        }
        if (m_drop)
        {
            const auto _r = m_drop->preview;
            const auto _w = std::min(3, _r.width);
            const auto _h = std::min(3, _r.height);
            for (si4 offset : { 0, _r.width - _w })
            {
                buffer.commands.emplace_back(DrawRectangle{ { _r.x + offset, _r.y, _w, _r.height }, _accent });
            }
            for (si4 offset : { 0, _r.height - _h })
            {
                buffer.commands.emplace_back(DrawRectangle{ { _r.x, _r.y + offset, _r.width, _h }, _accent });
            }
        }
    }
}
