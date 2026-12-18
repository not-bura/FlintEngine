#include "UI.h"
#include <algorithm>
#include <atomic>
#include <stdexcept>

namespace FlintEngine::UI
{
    StringId Definition::AddString(std::string text)
    {
        strings.emplace_back(std::move(text));
        return { static_cast<ui4>(strings.size() - 1) };
    }

    std::string_view Definition::Get(StringId id) const
    {
        return strings.at(id.value).View();
    }

    si4 Style::PixelHeight(si4 fallback) const
    {
        const auto* _px = std::get_if<Pixels>(&height);
        return _px && _px->value > 0 ? _px->value : fallback;
    }

    si4 Style::PixelWidth(si4 fallback) const
    {
        const auto* _px = std::get_if<Pixels>(&width);
        return _px && _px->value > 0 ? _px->value : fallback;
    }

    Rect Tree::BoundsOf(std::string_view id) const
    {
        const auto _it = m_ids.find(id);
        return _it == m_ids.end() ? Rect{} : Bounds(_it->second);
    }

    const Style& Tree::StyleOf(std::string_view id) const
    {
        static const Style _default{};
        const auto _it = m_ids.find(id);
        return _it == m_ids.end() ? _default : m_states[_it->second.value].style;
    }

    Tree::Tree(std::shared_ptr<const Definition> source)
        : m_source(std::move(source))
    {
        static std::atomic<ui8> _next{ 1 };
        m_generation = _next++;
        if (!m_source || m_source->elements.empty())
        {
            throw std::invalid_argument("Missing root");
        }

        m_states.reserve(m_source->elements.size());
        for (const auto& node : m_source->elements)
        {
            if (m_states.empty() ? node.parent != Index{} : node.parent.value >= m_states.size())
            {
                throw std::invalid_argument("Invalid parent");
            }
            auto& _state = m_states.emplace_back();
            _state.text = node.text;
            auto& _style = _state.style;
            const auto& _type = m_source->Get(node.type);
            const Index _index{ static_cast<ui4>(m_states.size() - 1) };
            if (node.id.value)
            {
                m_ids.emplace(m_source->Get(node.id), _index);
            }
            m_templates.push_back(_type == "template" || (_index.value && m_templates[node.parent.value]));
            _style.horizontal = _type == "row";
            if (_type == "menu" && _index.value)
            {
                _style.background = m_states[node.parent.value].style.background;
            }
            if (_type == "button")
            {
                _style.background = { 47, 53, 63, 255 };
                _style.color = { 232, 239, 246, 255 };
            }

            for (ui4 i = 0; i < node.propertyCount; ++i)
            {
                const auto& _property = m_source->properties.at(node.propertyStart + i);
                const auto& _name = m_source->Get(_property.name);
                const auto& _value = _property.value;
                if (_name == "width" || _name == "height")
                {
                    auto& _axis = _name == "width" ? _style.width : _style.height;
                    if (const auto* _px = std::get_if<Pixels>(&_value))
                    {
                        _axis = *_px;
                    }
                    else
                    {
                        _axis = std::get<Percent>(_value);
                    }
                }
                else if (_name == "enabled")
                {
                    _style.enabled = std::get<bool>(_value);
                }
                else if (_name == "color" || _name == "background")
                {
                    (_name == "color" ? _style.color : _style.background) = std::get<Color32>(_value);
                }
            }
        }
        m_layouts.resize(m_states.size());
        m_first.resize(m_states.size());
        m_next.resize(m_states.size());
        for (ui4 i = static_cast<ui4>(m_states.size()) - 1; i > 0; --i)
        {
            auto& _first = m_first[m_source->elements[i].parent.value];
            m_next[i] = _first;
            _first = { i };
        }
    }

    ElementHandle Tree::Handle(Index index) const
    {
        if (index.value >= m_states.size())
        {
            return {};
        }
        return { index, m_generation };
    }

    State* Tree::Resolve(ElementHandle handle)
    {
        if (handle.generation != m_generation || handle.index.value >= m_states.size())
        {
            return nullptr;
        }
        return &m_states[handle.index.value];
    }

    Rect Tree::Bounds(Index index) const
    {
        return m_layouts.at(index.value).bounds;
    }

    void Tree::Arrange(Rect bounds)
    {
        ArrangeRange(bounds, 0, m_states.size());
    }

    void Tree::ArrangeRange(Rect bounds, size first, size end)
    {
        // NOTE: Reserve fixed and relative space before sharing the remainder.
        const auto _length = [](const auto& spec, si4 available)
        {
            if (const auto* _px = std::get_if<Pixels>(&spec))
            {
                return std::clamp(_px->value, 0, available);
            }
            if (const auto* _percent = std::get_if<Percent>(&spec))
            {
                return static_cast<si4>(std::clamp<sf8>(_percent->value, 0, 100) * available / 100);
            }
            return available;
        };

        for (size i = first; i < end; ++i)
        {
            if (m_templates[i])
            {
                continue;
            }
            const auto& _style = m_states[i].style;
            auto& _layout = m_layouts[i];
            auto& _rect = _layout.bounds;
            const auto _parent = m_source->elements[i].parent.value;
            _rect = i ? m_layouts[_parent].bounds : bounds;
            _rect.width = _length(_style.width, _rect.width);
            _rect.height = _length(_style.height, _rect.height);
            if (i)
            {
                auto& _p = m_layouts[_parent];
                const bool _row = m_states[_parent].style.horizontal;
                auto& _extent = _row ? _rect.width : _rect.height;
                const auto _total = _row ? _p.bounds.width : _p.bounds.height;
                if ((_row ? _style.width : _style.height).index() == 0)
                {
                    _extent = _p.free / _p.flexible--;
                    _p.free -= _extent;
                }
                _extent = std::min(_extent, _total - _p.offset);
                (_row ? _rect.x : _rect.y) += _p.offset;
                _p.offset += _extent;
            }

            const auto& _placement = m_states[i].placement;
            if (_placement)
            {
                _rect = *_placement;
            }
            _layout.offset = 0;
            _layout.flexible = 0;
            const auto _total = _style.horizontal ? _rect.width : _rect.height;
            _layout.free = _total;
            for (auto child = m_first[i]; child != Index{}; child = m_next[child.value])
            {
                if (m_templates[child.value])
                {
                    continue;
                }
                const auto& _child = m_states[child.value].style;
                const auto& _spec = _style.horizontal ? _child.width : _child.height;
                if (_spec.index() == 0)
                {
                    ++_layout.flexible;
                }
                else
                {
                    _layout.free = std::max(0, _layout.free - _length(_spec, _total));
                }
            }
        }
    }

    ElementHandle Tree::HitTest(si4 x, si4 y) const
    {
        for (size i = m_states.size(); i > 0; --i)
        {
            const auto& _b = m_layouts[i - 1].bounds;
            if (x >= _b.x && y >= _b.y && x < _b.x + _b.width && y < _b.y + _b.height)
            {
                return Handle({ static_cast<ui4>(i - 1) });
            }
        }
        return {};
    }

    void DrawCommandBuffer::Add(Rect bounds, const Style& style, Text text, bool selected)
    {
        if (bounds.width <= 0 || bounds.height <= 0)
        {
            return;
        }
        commands.emplace_back(DrawRectangle{ bounds, selected ? Color32{ 36, 88, 100, 255 } : style.background });
        const auto* _id = std::get_if<StringId>(&text);
        if (_id ? _id->value != 0 : std::get<1>(text) != nullptr)
        {
            commands.emplace_back(TextCommand{ bounds, style.color, std::move(text) });
        }
    }

    void Tree::Emit(DrawCommandBuffer& buffer) const
    {
        auto& _commands = buffer.commands;
        _commands.clear();
        buffer.source = m_source;
        _commands.reserve(m_states.size() * 2);
        for (ui4 i = 0; i < m_states.size(); ++i)
        {
            const auto& _state = m_states[i];
            const auto _rect = m_layouts[i].bounds;
            buffer.Add(_rect, _state.style, _state.text, _state.selected);
        }
    }
}
