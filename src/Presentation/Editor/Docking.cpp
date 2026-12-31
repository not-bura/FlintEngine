#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Math.h"
#include "Domain/Std/Values.h"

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

        FlintEngine::List<Index> Children(const Definition& source, Index parent)
        {
            FlintEngine::List<Index> _children;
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
        : m_titleWidths(FlintEngine::List<si4>::WithSize(source.elements.size()))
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
                throw FlintStd::runtime_error("Expected one dock with one root");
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
            throw FlintStd::runtime_error("Dock nesting too deep");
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
                    throw FlintStd::runtime_error("Expected panel with ID and title");
                }
                m_titleWidths[child.value] = static_cast<si4>(source.Get(_panel.text).size()) * 7;
                tree.Resolve(tree.Handle(child))->text = StringId{};
            }
            _node.tabs = _children;
            m_panels.insert(m_panels.end(), _children.begin(), _children.end());
            _node.active = _children.front();
            return _node;
        }
        if ((_type != "horizontal" && _type != "vertical") || _children.size() != 2)
        {
            throw FlintStd::runtime_error("Expected two split children or nonempty tabs");
        }
        _node.horizontal = _type == "horizontal";
        for (ui4 i = 0; i < _element.propertyCount; ++i)
        {
            const auto& _prop = source.properties[_element.propertyStart + i];
            if (source.Get(_prop.name) == "ratio")
            {
                const auto* _ratio = FlintStd::get_if<sf4>(&_prop.value);
                if (!_ratio || *_ratio <= 0 || *_ratio >= 1)
                {
                    throw FlintStd::runtime_error("Expected ratio between 0 and 1");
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

    // NOTE: Each copy uses a separate index range so its identity survives window transfers.
    Index Docking::TypeOf(Index panel) const
    {
        return panel == Index{} ? panel : Index{ static_cast<ui4>(panel.value % m_titleWidths.size()) };
    }

    Index Docking::NextInstance(Index panel) const
    {
        return { panel.value + static_cast<ui4>(m_titleWidths.size()) };
    }

    Rect Docking::ContentBounds(const Tree& tree, Index panel) const
    {
        return TypeOf(panel) == panel ? tree.Bounds(panel) : m_copies.at(panel.value);
    }

    bool Docking::Detached(Index panel) const
    {
        if (panel != TypeOf(panel) && !m_copies.contains(panel.value))
        {
            return true;
        }
        return FlintStd::find(m_detached.begin(), m_detached.end(), panel) != m_detached.end();
    }

    // NOTE: Keep the original split and tab order while a floating panel is away.
    si4 Docking::Measure(Node& node)
    {
        node.bounds = {};
        node.divider = {};
        for (auto& fold : node.folds)
        {
            fold.toggle = fold.pin = {};
        }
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
        for (auto& entry : m_copies)
        {
            entry.second = {};
        }
        for (auto panel : m_panels)
        {
            tree.Resolve(tree.Handle(panel))->placement = Rect{};
        }
        tree.Arrange(m_floating ? Rect{} : bounds, m_host, [&](Rect host)
        {
            m_headers.clear();
            m_backgrounds.clear();
            m_scrollButtons.clear();
            tree.Resolve(tree.Handle(m_host))->style.background = tree.StyleOf("menubar").background;
            Measure(m_root);
            Place(m_root, m_floating ? bounds : host, tree);
        });
    }

    void Docking::SetTitleWidth(Index panel, si4 width)
    {
        m_titleWidths.at(panel.value) = width;
    }

    si4 Docking::SplitExtent(Rect bounds, bool row, sf4 ratio, si4 space) const
    {
        const auto _min = FlintStd::min(row ? 110 : 60, space / 2);
        const auto _rightMin = m_floating && row && bounds.y == 0 && bounds.x + bounds.width == m_root.bounds.width
                                   ? FlintStd::min(space - _min, 3 * CAPTION_BUTTON_WIDTH + 110)
                                   : _min;
        return FlintStd::clamp(static_cast<si4>(space * ratio), _min, space - _rightMin);
    }

    void Docking::Place(Node& node, Rect bounds, Tree& tree)
    {
        node.bounds = bounds;
        if (!node.visible)
        {
            m_backgrounds.push_back(bounds);
            return;
        }
        if (node.children.empty())
        {
            const bool _floating = m_floating && bounds.y == 0;
            const auto _height = FlintStd::min(_floating ? FLOATING_HEADER_HEIGHT : HEADER_HEIGHT, bounds.height);
            const auto _inset = _floating ? FlintStd::min(FLOATING_INSET, _height) : 0;
            const auto _available =
                _floating ? FlintStd::min(bounds.width, m_root.bounds.width - bounds.x - 3 * CAPTION_BUTTON_WIDTH - 42)
                          : bounds.width;
            m_backgrounds.push_back({ bounds.x, bounds.y, bounds.width, _height });
            PlaceTabs(node,
                      { bounds.x + _inset, bounds.y + _inset, FlintStd::max(0, _available - _inset), _height - _inset });
            const Rect _content{ bounds.x, bounds.y + _height, bounds.width, bounds.height - _height };
            if (TypeOf(node.active) == node.active)
            {
                tree.Resolve(tree.Handle(node.active))->placement = _content;
            }
            else
            {
                m_copies.at(node.active.value) = _content;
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
        const auto _gap = FlintStd::min(DIVIDER_WIDTH, _total);
        const auto _space = _total - _gap;
        const auto _strip = FlintStd::min(HEADER_HEIGHT, _space / 2);
        const auto _first = node.collapsed == 0   ? _strip
                            : node.collapsed == 1 ? _space - _strip
                                                  : SplitExtent(bounds, _row, node.ratio, _space);
        (_row ? _left.width : _left.height) = _first;
        (_row ? _bar.x : _bar.y) += _first;
        (_row ? _bar.width : _bar.height) = _gap;
        (_row ? _right.x : _right.y) += _first + _gap;
        (_row ? _right.width : _right.height) = _space - _first;
        m_backgrounds.push_back(_bar);
        for (si4 i = 0; i < 2; ++i)
        {
            auto& _fold = node.folds[i];
            const auto _span = _row ? _bar.height : _bar.width;
            const bool _both = node.folds[0].enabled && node.folds[1].enabled;
            if (_fold.enabled && _span >= (_both ? 80 : 36))
            {
                const auto _shift = _both ? (i ? 19 : -19) : 0;
                const auto _cx = _bar.x + _bar.width / 2;
                const auto _cy = _bar.y + _bar.height / 2;
                _fold.toggle =
                    _row ? Rect{ _cx - 8, _cy + _shift - 17, 16, 17 } : Rect{ _cx + _shift - 17, _cy - 8, 17, 16 };
                _fold.pin = _fold.toggle;
                (_row ? _fold.pin.y : _fold.pin.x) += 17;
            }
            const auto _area = i ? _right : _left;
            if (node.collapsed == i)
            {
                PlaceStrip(node.children[i], _area, _row);
            }
            else
            {
                Place(node.children[i], _area, tree);
            }
        }
    }

    void Docking::PlaceStrip(Node& node, Rect bounds, bool vertical)
    {
        m_backgrounds.push_back(bounds);
        auto& _extent = vertical ? bounds.height : bounds.width;
        auto& _offset = vertical ? bounds.y : bounds.x;
        auto _count = node.visible;
        const auto _place = [&](auto&& self, const Node& branch) -> void
        {
            for (const auto& child : branch.children)
            {
                self(self, child);
            }
            for (auto panel : branch.tabs)
            {
                if (Detached(panel))
                {
                    continue;
                }
                auto _tab = bounds;
                const auto _width = FlintStd::min(m_titleWidths[TypeOf(panel).value] + TAB_PADDING, _extent / _count--);
                (vertical ? _tab.height : _tab.width) = _width;
                m_headers.push_back({ panel, _tab, false, true, vertical });
                _offset += _width;
                _extent -= _width;
            }
        };
        _place(_place, node);
    }

    Docking::Node* Docking::Find(Node& node, Index panel)
    {
        if (FlintStd::find(node.tabs.begin(), node.tabs.end(), panel) != node.tabs.end())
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

    FlintEngine::List<Index> Docking::AttachedCopies() const
    {
        FlintEngine::List<Index> _copies;
        _copies.reserve(m_copies.size());
        for (const auto& entry : m_copies)
        {
            if (!Detached({ entry.first }))
            {
                _copies.push_back({ entry.first });
            }
        }
        return _copies;
    }

    FlintEngine::List<Index> Docking::Panels() const
    {
        auto _visible = m_panels;
        for (const auto& entry : m_copies)
        {
            _visible.push_back({ entry.first });
        }
        FlintStd::erase_if(_visible, [&](Index panel) { return Detached(panel); });
        return _visible;
    }

    Index Docking::TabAt(si4 x, si4 y) const
    {
        for (const auto& tab : m_headers)
        {
            if (Contains(tab.bounds, x, y))
            {
                return tab.panel;
            }
        }
        return {};
    }

    Index Docking::HeaderAt(si4 x, si4 y)
    {
        if (const auto _tab = TabAt(x, y); _tab != Index{})
        {
            return _tab;
        }
        const auto* _node = At(m_root, x, y);
        if (!_node || !_node->visible || !_node->children.empty())
        {
            return {};
        }
        const auto _height = m_floating && !_node->bounds.y ? FLOATING_HEADER_HEIGHT : HEADER_HEIGHT;
        return y < _node->bounds.y + _height ? _node->active : Index{};
    }

    void Docking::AddTab(Index target, Index panel)
    {
        auto* _group = Find(m_root, target);
        if (!_group || Detached(target) || !Find(m_initial, TypeOf(panel)) || Busy())
        {
            return;
        }
        if (TypeOf(panel) != panel)
        {
            m_copies.try_emplace(panel.value, Rect{});
        }
        FlintStd::erase(m_detached, panel);
        if (Find(m_root, panel) != _group)
        {
            Remove(m_root, panel);
            _group = Find(m_root, target);
            _group->tabs.push_back(panel);
        }
        Select(panel);
    }

    FlintEngine::List<Index> Docking::Tabs(Index panel)
    {
        auto* _group = Find(m_root, panel);
        if (!_group)
        {
            return {};
        }
        auto _tabs = _group->tabs;
        FlintStd::erase_if(_tabs, [&](Index item) { return Detached(item); });
        return _tabs;
    }

    void Docking::MoveTab(Index panel, si4 position)
    {
        const auto _tabs = Tabs(panel);
        if (position < 0 || static_cast<size>(position) >= _tabs.size() || Detached(panel))
        {
            return;
        }
        auto* _group = Find(m_root, panel);
        auto& _order = _group->tabs;
        const auto _from = FlintStd::find(_order.begin(), _order.end(), panel);
        const auto _to = FlintStd::find(_order.begin(), _order.end(), _tabs[position]);
        if (_from < _to)
        {
            FlintStd::rotate(_from, _from + 1, _to + 1);
        }
        else if (_from > _to)
        {
            FlintStd::rotate(_to, _from, _from + 1);
        }
        _group->scrollAnchor = {};
    }

    Docking::Node* Docking::FoldFor(Index panel, si4& side)
    {
        auto* _node = &m_root;
        Node* _found = nullptr;
        if (!Find(m_root, panel))
        {
            return nullptr;
        }
        while (!_node->children.empty())
        {
            const si4 _side = Find(_node->children[0], panel) ? 0 : 1;
            if (_node->folds[_side].enabled)
            {
                _found = _node;
                side = _side;
                if (_node->collapsed == _side)
                {
                    break;
                }
            }
            _node = &_node->children[_side];
        }
        return _found;
    }

    bool Docking::CanDisableFold(Index panel)
    {
        si4 _side{};
        return FoldFor(panel, _side) != nullptr;
    }

    void Docking::DisableFold(Index panel, si4 x, si4 y)
    {
        si4 _side{};
        auto* _node = ControlAt(m_root, x, y);
        if (_node)
        {
            const auto& _first = _node->folds[0];
            _side = Contains(_first.toggle, x, y) || Contains(_first.pin, x, y) ? 0 : 1;
        }
        else
        {
            _node = FoldFor(panel, _side);
        }
        if (!_node)
        {
            return;
        }
        _node->folds[_side] = {};
        if (_node->collapsed == _side)
        {
            _node->collapsed = -1;
        }
        if (_node->lastFold == _side)
        {
            _node->lastFold = -1;
        }
    }

    Docking::Node* Docking::ControlAt(Node& node, si4 x, si4 y)
    {
        if (!Contains(node.bounds, x, y))
        {
            return nullptr;
        }
        for (const auto& fold : node.folds)
        {
            if (Contains(fold.toggle, x, y) || Contains(fold.pin, x, y))
            {
                return &node;
            }
        }
        for (auto& child : node.children)
        {
            if (auto* _hit = ControlAt(child, x, y))
            {
                return _hit;
            }
        }
        return nullptr;
    }

    bool Docking::HasControl(si4 x, si4 y)
    {
        return ControlAt(m_root, x, y) != nullptr;
    }

    bool Docking::Dismiss(Node& node, si4 x, si4 y)
    {
        bool _changed = false;
        const auto _side = node.lastFold;
        if (_side >= 0 && node.collapsed < 0 && !node.folds[_side].pinned && node.children[0].visible &&
            node.children[1].visible && !Contains(node.children[_side].bounds, x, y) && !Contains(node.divider, x, y) &&
            !Contains(node.folds[_side].toggle, x, y) && !Contains(node.folds[_side].pin, x, y))
        {
            node.collapsed = _side;
            _changed = true;
        }
        for (auto& child : node.children)
        {
            _changed |= Dismiss(child, x, y);
        }
        return _changed;
    }

    bool Docking::DismissOutside(si4 x, si4 y)
    {
        return !Busy() && Dismiss(m_root, x, y);
    }

    bool Docking::ExpandAt(si4 x, si4 y)
    {
        if (auto* _node = ControlAt(m_root, x, y))
        {
            for (si4 i = 0; i < 2; ++i)
            {
                auto& _fold = _node->folds[i];
                if (Contains(_fold.pin, x, y))
                {
                    _fold.pinned = !_fold.pinned;
                    _node->lastFold = i;
                    _node->collapsed = -1;
                    return true;
                }
                if (Contains(_fold.toggle, x, y))
                {
                    _node->lastFold = i;
                    _node->collapsed = _node->collapsed == i ? -1 : i;
                    return true;
                }
            }
        }
        for (const auto& tab : m_headers)
        {
            if (tab.strip && Contains(tab.bounds, x, y))
            {
                return Select(tab.panel);
            }
        }
        return false;
    }

    bool Docking::Select(Index panel)
    {
        if (Detached(panel))
        {
            return false;
        }
        if (auto* _group = Find(m_root, panel))
        {
            auto* _parent = &m_root;
            while (_parent != _group)
            {
                const si4 _side = Find(_parent->children[0], panel) ? 0 : 1;
                if (_parent->collapsed == _side)
                {
                    _parent->collapsed = -1;
                }
                _parent = &_parent->children[_side];
            }
            _group->scrollAnchor = {};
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
            if (!Contains(_node->divider, x, y))
            {
                return false;
            }
            m_resize = _node;
            m_originalSide = _node->collapsed;
            m_original = _node->ratio;
            return true;
        }
        for (const auto& tab : m_headers)
        {
            if (Contains(tab.bounds, x, y))
            {
                m_drag = tab.panel;
                return true;
            }
        }
        return false;
    }

    FlintStd::optional<bool> Docking::HorizontalDivider(si4 x, si4 y)
    {
        const auto* _node = m_resize ? m_resize : At(m_root, x, y);
        if (_node && _node->visible && !_node->children.empty() && (m_resize || Contains(_node->divider, x, y)))
        {
            return _node->horizontal;
        }
        return FlintStd::nullopt;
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
        if (!Find(m_initial, TypeOf(panel)))
        {
            throw FlintStd::invalid_argument("Unknown floating panel");
        }
        End(true);
        m_floating = true;
        m_copies.clear();
        if (TypeOf(panel) != panel)
        {
            m_copies.emplace(panel.value, Rect{});
        }
        m_detached = m_panels;
        FlintStd::erase(m_detached, panel);
        m_root = {};
        m_root.tabs.push_back(panel);
        m_root.active = panel;
    }

    bool Docking::BeginReturn(Index panel)
    {
        if (Busy() || !Detached(panel) || !Find(m_initial, TypeOf(panel)))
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
        if (TypeOf(panel) != panel && !Find(m_root, panel))
        {
            if (auto* _group = Find(m_root, TypeOf(panel)))
            {
                m_copies.try_emplace(panel.value, Rect{});
                _group->tabs.push_back(panel);
                FlintStd::erase(m_detached, panel);
                Select(panel);
            }
            return;
        }
        if (!FlintStd::erase(m_detached, panel))
        {
            return;
        }
        End(true);
        Select(panel);
    }

    bool Docking::TabDrop(si4 x, si4 y)
    {
        auto* _group = Find(m_root, m_drag);
        if (!_group || _group->visible < 2 || Detached(m_drag) || !Contains(_group->bounds, x, y))
        {
            return false;
        }
        const auto _tabs = Tabs(m_drag);
        const auto _from = FlintStd::find(_tabs.begin(), _tabs.end(), m_drag) - _tabs.begin();
        si4 _position = -1;
        Rect _marker{};
        for (const auto& tab : m_headers)
        {
            if (tab.strip || y < tab.bounds.y || y >= tab.bounds.y + tab.bounds.height)
            {
                continue;
            }
            const auto _it = FlintStd::find(_tabs.begin(), _tabs.end(), tab.panel);
            if (_it == _tabs.end())
            {
                continue;
            }
            _position = static_cast<si4>(_it - _tabs.begin());
            _marker = tab.bounds;
            if (x < _marker.x + _marker.width)
            {
                break;
            }
        }
        if (_position < 0)
        {
            return false;
        }
        if (_position != _from)
        {
            if (_position > _from)
            {
                _marker.x += _marker.width - 3;
            }
            _marker.width = 3;
            m_drop = Drop{ m_drag, Zone::Center, _marker, {}, _position };
        }
        return true;
    }

    bool Docking::EdgeDrop(Node& node, si4 x, si4 y)
    {
        const auto _b = node.bounds;
        if (!Contains(_b, x, y) || node.children.empty())
        {
            return false;
        }
        // NOTE: Visit outer splits first so a shared edge can span several nested panels.
        const auto _left = x - _b.x;
        const auto _top = y - _b.y;
        const auto _right = _b.width - _left - 1;
        const auto _bottom = _b.height - _top - 1;
        const auto _distance = FlintStd::min({ _left, _right, _top, _bottom });
        if (_distance >= EDGE_DISTANCE || !node.children[0].visible || !node.children[1].visible)
        {
            return EdgeDrop(node.children[0], x, y) || EdgeDrop(node.children[1], x, y);
        }

        // NOTE: Removing the dragged leaf can promote its sibling. Keep panel IDs across that change.
        Index _first{}, _last{};
        const auto _anchors = [&](auto&& self, const Node& branch) -> void
        {
            for (auto panel : branch.tabs)
            {
                if (panel != m_drag && !Detached(panel))
                {
                    if (_first == Index{})
                    {
                        _first = panel;
                    }
                    _last = panel;
                }
            }
            for (const auto& child : branch.children)
            {
                self(self, child);
            }
        };
        _anchors(_anchors, node);
        if (_first == Index{})
        {
            return false;
        }
        const bool _row = _distance == _left || _distance == _right;
        const bool _after = _row ? _distance == _right : _distance == _bottom;
        const auto _zone = _row ? (_after ? Zone::Right : Zone::Left) : (_after ? Zone::Bottom : Zone::Top);
        auto _preview = _b;
        auto& _extent = _row ? _preview.width : _preview.height;
        const auto _space = FlintStd::max(0, _extent - DIVIDER_WIDTH);
        const auto _split = SplitExtent(_b, _row, _after ? 1.f - EDGE_RATIO : EDGE_RATIO, _space);
        _extent = _after ? _space - _split : _split;
        if (_after)
        {
            (_row ? _preview.x : _preview.y) += _split + DIVIDER_WIDTH;
        }
        m_drop = Drop{ _first, _zone, _preview, _last };
        return true;
    }

    void Docking::Move(si4 x, si4 y)
    {
        if (m_resize)
        {
            const auto& _b = m_resize->bounds;
            const bool _row = m_resize->horizontal;
            const auto _length = FlintStd::max(1, (_row ? _b.width : _b.height) - DIVIDER_WIDTH);
            const auto _delta = _row ? x - m_x : y - m_y;
            const auto _position = _row ? x - _b.x : y - _b.y;
            const auto _edge = FlintStd::min(HEADER_HEIGHT + 4, _length / 4);
            m_resize->collapsed = _position <= _edge ? 0 : _position >= _length - _edge ? 1 : -1;
            if (!_delta)
            {
                m_resize->collapsed = m_originalSide;
                m_resize->ratio = m_original;
                return;
            }
            if (m_resize->collapsed >= 0)
            {
                m_resize->ratio = m_original;
            }
            else
            {
                const auto _ratio = m_originalSide < 0 ? m_original + static_cast<sf4>(_delta) / _length
                                                       : static_cast<sf4>(_position) / _length;
                m_resize->ratio = FlintStd::clamp(_ratio, 0.f, 1.f);
            }
            return;
        }
        m_drop.reset();
        if (m_drag == Index{} || (FlintStd::abs(x - m_x) < 5 && FlintStd::abs(y - m_y) < 5))
        {
            return;
        }
        // NOTE: Keep a narrow outer drop zone reachable above a row of draggable tabs.
        if (y >= m_root.bounds.y + 4 && TabDrop(x, y))
        {
            return;
        }
        auto* _group = At(m_root, x, y);
        // NOTE: Keep the workspace perimeter available for full-width or full-height splits.
        const auto& _root = m_root.bounds;
        const bool _perimeter = x < _root.x + EDGE_DISTANCE || x >= _root.x + _root.width - EDGE_DISTANCE ||
                                y < _root.y + EDGE_DISTANCE || y >= _root.y + _root.height - EDGE_DISTANCE;
        const bool _local = !_perimeter && _group && _group->visible > 1 && !Detached(m_drag) &&
                            _group == Find(m_root, m_drag);
        if (!_local && EdgeDrop(m_root, x, y))
        {
            return;
        }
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
        const auto _header = m_floating && _b.y == 0 ? FLOATING_HEADER_HEIGHT : HEADER_HEIGHT;
        if (y >= _b.y + _header)
        {
            const auto _dy = static_cast<sf4>(y - _b.y - _header) / (_b.height - _header);
            if (_dx < 0.23f || _dx > 0.77f)
            {
                _zone = _dx < 0.5f ? Zone::Left : Zone::Right;
            }
            else if (_dy < 0.3f || _dy > 0.75f)
            {
                _zone = _dy < 0.5f ? Zone::Top : Zone::Bottom;
            }
            if (_zone != Zone::Center)
            {
                const bool _row = _zone == Zone::Left || _zone == Zone::Right;
                auto& _extent = _row ? _b.width : _b.height;
                const auto _space = FlintStd::max(0, _extent - DIVIDER_WIDTH);
                const auto _split = SplitExtent(_b, _row, 0.5f, _space);
                const bool _after = _zone == Zone::Right || _zone == Zone::Bottom;
                _extent = _after ? _space - _split : _split;
                if (_after)
                {
                    (_row ? _b.x : _b.y) += _split + DIVIDER_WIDTH;
                }
            }
        }
        if (_target == m_drag)
        {
            const auto _tabs = Tabs(m_drag);
            if (_tabs.size() < 2)
            {
                return;
            }
            _target = _tabs.front() == m_drag ? _tabs.back() : _tabs.front();
        }
        m_drop = Drop{ _target, _zone, _b };
    }

    bool Docking::Remove(Node& node, Index panel)
    {
        if (node.children.empty())
        {
            FlintStd::erase(node.tabs, panel);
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
                Node _survivor = FlintStd::move(node.children[1 - i]);
                node = FlintStd::move(_survivor);
                break;
            }
        }
        return false;
    }

    void Docking::Commit()
    {
        if (m_drop->position >= 0)
        {
            MoveTab(m_drag, m_drop->position);
            Select(m_drag);
            return;
        }
        if (m_drop->target == Index{})
        {
            Restore(m_drag);
            return;
        }
        if (TypeOf(m_drag) != m_drag)
        {
            m_copies.try_emplace(m_drag.value, Rect{});
        }
        FlintStd::erase(m_detached, m_drag);
        Remove(m_root, m_drag);
        auto* _branch = &m_root;
        const bool _edge = m_drop->opposite != Index{};
        if (_edge)
        {
            while (!_branch->children.empty())
            {
                const auto _side = Find(_branch->children[0], m_drop->target) ? 0 : 1;
                if (!Find(_branch->children[_side], m_drop->opposite))
                {
                    break;
                }
                _branch = &_branch->children[_side];
            }
        }
        else
        {
            _branch = Find(m_root, m_drop->target);
        }
        auto& _target = *_branch;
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
        if (_edge)
        {
            _split.ratio = _side ? 1.f - EDGE_RATIO : EDGE_RATIO;
        }
        _split.children[_side].tabs.push_back(m_drag);
        _split.children[_side].active = m_drag;
        _split.children[1 - _side] = FlintStd::move(_target);
        _target = FlintStd::move(_split);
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
            m_resize->collapsed = m_originalSide;
        }
        if (m_resize && !cancel && m_resize->collapsed >= 0)
        {
            m_resize->lastFold = m_resize->collapsed;
            m_resize->folds[m_resize->collapsed].enabled = true;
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
        m_copies.clear();
        m_detached.clear();
        m_floating = false;
        m_root = m_initial;
    }

    void Docking::PlaceTabs(Node& node, Rect area)
    {
        const auto _tabs = Tabs(node.active);
        const auto _count = static_cast<si4>(_tabs.size());
        if (!_count)
        {
            return;
        }
        const auto _width = [&](si4 i) { return m_titleWidths[TypeOf(_tabs[i]).value] + TAB_PADDING; };
        si4 _total = 0;
        for (si4 i = 0; i < _count; ++i)
        {
            _total += _width(i);
        }
        if (_count > 1 && _total > area.width)
        {
            const auto _button = FlintStd::min(20, area.width / 4);
            area.width -= 2 * _button;
            const auto _last = _total - area.width;
            node.scrollOffset = FlintStd::clamp(node.scrollOffset, 0, _last);
            if (node.scrollAnchor != node.active)
            {
                si4 _left = 0;
                for (si4 i = 0; i < _count; ++i)
                {
                    if (_tabs[i] == node.active)
                    {
                        node.scrollOffset =
                            FlintStd::clamp(node.scrollOffset, _left + FlintStd::min(0, _width(i) - area.width), _left);
                        break;
                    }
                    _left += _width(i);
                }
            }
            area.x += _button;
            m_scrollButtons.push_back(
                { node.active, { area.x - _button, area.y, _button, area.height }, -1, node.scrollOffset > 0, area });
            m_scrollButtons.push_back({ node.active,
                                        { area.x + area.width, area.y, _button, area.height },
                                        1,
                                        node.scrollOffset < _last,
                                        area });
        }
        else
        {
            node.scrollOffset = 0;
            node.scrollAnchor = {};
        }
        auto _x = area.x - node.scrollOffset;
        for (si4 i = 0; i < _count && _x < area.x + area.width; ++i)
        {
            const Rect _label{ _x, area.y, _width(i), area.height };
            const auto _left = FlintStd::max(area.x, _x);
            _x += _label.width;
            const auto _right = FlintStd::min(area.x + area.width, _x);
            if (_right > _left)
            {
                m_headers.push_back({ _tabs[i],
                                      { _left, area.y, _right - _left, area.height },
                                      _tabs[i] == node.active,
                                      false,
                                      false,
                                      _label });
            }
        }
    }

    bool Docking::ScrollButtonAt(si4 x, si4 y) const
    {
        return FlintStd::ranges::any_of(m_scrollButtons, [&](const auto& button) { return Contains(button.bounds, x, y); });
    }

    bool Docking::ScrollTabs(si4 x, si4 y, si4 pixels)
    {
        for (const auto& button : m_scrollButtons)
        {
            if (Contains(button.bounds, x, y) || (pixels && Contains(button.viewport, x, y)))
            {
                if (pixels || button.enabled)
                {
                    auto* _group = Find(m_root, button.group);
                    _group->scrollOffset +=
                        pixels ? pixels : button.direction * FlintStd::clamp(button.viewport.width, 1, 100);
                    _group->scrollAnchor = _group->active;
                }
                return true;
            }
        }
        return false;
    }

    void Docking::EmitControls(const Node& node, DrawCommandBuffer& buffer, const Tree& tree)
    {
        for (const auto& child : node.children)
        {
            EmitControls(child, buffer, tree);
        }
        const auto& _style = tree.StyleOf("dockTabActive");
        const auto _accent = tree.StyleOf("dockAccent").background;
        for (si4 i = 0; i < 2; ++i)
        {
            const auto& _fold = node.folds[i];
            if (!_fold.toggle.width)
            {
                continue;
            }
            buffer.Add(_fold.toggle, _style);
            buffer.Add(_fold.pin, _fold.pinned ? tree.StyleOf("dockAccent") : _style);
            const auto _cx = _fold.toggle.x + _fold.toggle.width / 2;
            const auto _cy = _fold.toggle.y + _fold.toggle.height / 2;
            const auto _sign = (i == 0) != (node.collapsed == i) ? -1 : 1;
            for (si4 j = -3; j <= 3; ++j)
            {
                const auto _d = _sign * (2 - FlintStd::abs(j));
                const auto _x = _cx + (node.horizontal ? _d : j);
                const auto _y = _cy + (node.horizontal ? j : _d);
                buffer.rectangles.emplace_back(DrawRectangle{ { _x - 1, _y - 1, 2, 2 }, _accent });
            }
            const auto _px = _fold.pin.x + _fold.pin.width / 2;
            const auto _py = _fold.pin.y + _fold.pin.height / 2;
            const auto _ink = _fold.pinned ? tree.StyleOf("menubar").background : _style.color;
            const auto _stroke = [&](si4 x, si4 y, si4 w, si4 h)
            {
                const Rect _r = _fold.pinned ? Rect{ _px + x, _py + y, w, h } : Rect{ _px - y - h + 1, _py + x, h, w };
                buffer.rectangles.emplace_back(DrawRectangle{ _r, _ink });
            };
            _stroke(-3, -5, 7, 1);
            _stroke(-2, -4, 1, 4);
            _stroke(2, -4, 1, 4);
            _stroke(-4, 0, 9, 1);
            _stroke(0, 1, 1, 5);
        }
    }

    void Docking::Emit(DrawCommandBuffer& buffer, const Tree& tree) const
    {
        const auto _accent = tree.StyleOf("dockAccent").background;
        for (const auto& bar : m_backgrounds)
        {
            buffer.Add(bar, tree.StyleOf("menubar"));
        }
        for (const auto& button : m_scrollButtons)
        {
            const auto _r = button.bounds;
            if (_r.width < 10 || _r.height < 10)
            {
                continue;
            }
            buffer.Add(_r, tree.StyleOf("dockTab"));
            const auto _ink = button.enabled ? _accent : tree.StyleOf("popupDisabled").color;
            for (si4 i = -3; i <= 3; ++i)
            {
                const auto _x = _r.x + _r.width / 2 + button.direction * (2 - FlintStd::abs(i));
                buffer.rectangles.emplace_back(DrawRectangle{ { _x - 1, _r.y + _r.height / 2 + i - 1, 2, 2 }, _ink });
            }
        }
        for (const auto& tab : m_headers)
        {
            auto _r = tab.bounds;
            const auto& _tab = tree.StyleOf(tab.active ? "dockTabActive" : "dockTab");
            buffer.Add(_r, _tab);
            auto _label = tab.strip ? _r : tab.label;
            if (!tab.strip)
            {
                _label.y += ACCENT_HEIGHT;
                _label.height -= ACCENT_HEIGHT;
            }
            buffer.AddLabel(TextCommand{
                _label, _tab.color, buffer.source->elements[TypeOf(tab.panel).value].text }, _r, tab.vertical);
            if (tab.active && _r.height >= ACCENT_HEIGHT)
            {
                _r.height = ACCENT_HEIGHT;
                buffer.rectangles.emplace_back(DrawRectangle{ _r, _accent });
            }
        }
    }

    void Docking::EmitOverlay(DrawCommandBuffer& buffer, const Tree& tree) const
    {
        EmitControls(m_root, buffer, tree);
        if (m_drop)
        {
            const auto _accent = tree.StyleOf("dockAccent").background;
            const auto _r = m_drop->preview;
            const auto _w = FlintStd::min(PREVIEW_BORDER, _r.width);
            const auto _h = FlintStd::min(PREVIEW_BORDER, _r.height);
            for (si4 offset : { 0, _r.width - _w })
            {
                buffer.rectangles.emplace_back(DrawRectangle{ { _r.x + offset, _r.y, _w, _r.height }, _accent });
            }
            for (si4 offset : { 0, _r.height - _h })
            {
                buffer.rectangles.emplace_back(DrawRectangle{ { _r.x, _r.y + offset, _r.width, _h }, _accent });
            }
        }
    }
}
