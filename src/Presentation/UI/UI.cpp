#include "UI.h"
#include <algorithm>
#include <atomic>
#include <stdexcept>

namespace FlintEngine::UI
{
    StringId Definition::AddString(std::string text)
    {
        m_strings.push_back(std::move(text));
        return { static_cast<ui4>(m_strings.size() - 1) };
    }

    const std::string& Definition::Get(StringId id) const
    {
        return m_strings.at(id.m_value);
    }

    Tree::Tree(std::shared_ptr<const Definition> source)
        : m_source(std::move(source))
    {
        static std::atomic<ui8> _next{ 1 };
        m_generation = _next++;
        if (!m_source || m_source->m_elements.empty())
        {
            throw std::invalid_argument("Missing root");
        }

        m_states.reserve(m_source->m_elements.size());
        for (const auto& node : m_source->m_elements)
        {
            if (m_states.empty() ? node.m_parent != Index{} : node.m_parent.m_value >= m_states.size())
            {
                throw std::invalid_argument("Invalid parent");
            }
            auto& _state = m_states.emplace_back();
            _state.m_text = node.m_text;
            auto& _style = _state.m_style;
            const auto& _type = m_source->Get(node.m_type);
            _style.m_horizontal = _type == "row";
            if (_type == "button")
            {
                _style.m_background = { 47, 53, 63, 255 };
                _style.m_color = { 232, 239, 246, 255 };
            }

            for (ui4 i = 0; i < node.m_propertyCount; ++i)
            {
                const auto& _property = m_source->m_properties.at(node.m_propertyStart + i);
                const auto& _name = m_source->Get(_property.m_name);
                const auto& _value = _property.m_value;
                if (_name == "width" || _name == "height")
                {
                    auto& _axis = _name == "width" ? _style.m_width : _style.m_height;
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
                    _style.m_enabled = std::get<bool>(_value);
                }
                else if (_name == "color" || _name == "background")
                {
                    (_name == "color" ? _style.m_color : _style.m_background) = std::get<Color32>(_value);
                }
            }
        }
        m_layouts.resize(m_states.size());
        m_first.resize(m_states.size());
        m_next.resize(m_states.size());
        for (ui4 i = static_cast<ui4>(m_states.size()) - 1; i > 0; --i)
        {
            auto& _first = m_first[m_source->m_elements[i].m_parent.m_value];
            m_next[i] = _first;
            _first = { i };
        }
    }

    ElementHandle Tree::Handle(Index index) const
    {
        if (index.m_value >= m_states.size())
        {
            return {};
        }
        return { index, m_generation };
    }

    State* Tree::Resolve(ElementHandle handle)
    {
        if (handle.m_generation != m_generation || handle.m_index.m_value >= m_states.size())
        {
            return nullptr;
        }
        return &m_states[handle.m_index.m_value];
    }

    Rect Tree::Bounds(Index index) const
    {
        return m_layouts.at(index.m_value).m_bounds;
    }

    void Tree::Arrange(Rect bounds)
    {
        // NOTE: Reserve fixed and relative space before sharing the remainder.
        const auto _length = [](const auto& spec, si4 available)
        {
            if (const auto* _px = std::get_if<Pixels>(&spec))
            {
                return std::clamp(_px->m_value, 0, available);
            }
            if (const auto* _percent = std::get_if<Percent>(&spec))
            {
                return static_cast<si4>(std::clamp<sf8>(_percent->m_value, 0, 100) * available / 100);
            }
            return available;
        };

        for (ui4 i = 0; i < m_states.size(); ++i)
        {
            const auto& _style = m_states[i].m_style;
            auto& _layout = m_layouts[i];
            auto& _rect = _layout.m_bounds;
            const auto _parent = m_source->m_elements[i].m_parent.m_value;
            _rect = i ? m_layouts[_parent].m_bounds : bounds;
            _rect.m_width = _length(_style.m_width, _rect.m_width);
            _rect.m_height = _length(_style.m_height, _rect.m_height);
            if (i)
            {
                auto& _p = m_layouts[_parent];
                const bool _row = m_states[_parent].m_style.m_horizontal;
                auto& _extent = _row ? _rect.m_width : _rect.m_height;
                const auto _total = _row ? _p.m_bounds.m_width : _p.m_bounds.m_height;
                if ((_row ? _style.m_width : _style.m_height).index() == 0)
                {
                    _extent = _p.m_free / _p.m_flexible--;
                    _p.m_free -= _extent;
                }
                _extent = std::min(_extent, _total - _p.m_offset);
                (_row ? _rect.m_x : _rect.m_y) += _p.m_offset;
                _p.m_offset += _extent;
            }

            const auto& _placement = m_states[i].m_placement;
            if (_placement)
            {
                _rect = *_placement;
            }
            _layout.m_offset = 0;
            _layout.m_flexible = 0;
            const auto _total = _style.m_horizontal ? _rect.m_width : _rect.m_height;
            _layout.m_free = _total;
            for (auto child = m_first[i]; child != Index{}; child = m_next[child.m_value])
            {
                const auto& _child = m_states[child.m_value].m_style;
                const auto& _spec = _style.m_horizontal ? _child.m_width : _child.m_height;
                if (_spec.index() == 0)
                {
                    ++_layout.m_flexible;
                }
                else
                {
                    _layout.m_free = std::max(0, _layout.m_free - _length(_spec, _total));
                }
            }
        }
    }

    ElementHandle Tree::HitTest(si4 x, si4 y) const
    {
        for (size i = m_states.size(); i > 0; --i)
        {
            const auto& _b = m_layouts[i - 1].m_bounds;
            if (x >= _b.m_x && y >= _b.m_y && x < _b.m_x + _b.m_width && y < _b.m_y + _b.m_height)
            {
                return Handle({ static_cast<ui4>(i - 1) });
            }
        }
        return {};
    }

    void Tree::Emit(DrawCommandBuffer& buffer) const
    {
        auto& _commands = buffer.m_commands;
        _commands.clear();
        buffer.m_source = m_source;
        _commands.reserve(m_states.size() * 2);
        for (ui4 i = 0; i < m_states.size(); ++i)
        {
            const auto& _state = m_states[i];
            const auto _rect = m_layouts[i].m_bounds;
            if (!_rect.m_width || !_rect.m_height)
            {
                continue;
            }
            const auto _color = _state.m_selected ? Color32{ 36, 88, 100, 255 } : _state.m_style.m_background;
            _commands.emplace_back(DrawRectangle{ _rect, _color });
            const auto* _id = std::get_if<StringId>(&_state.m_text);
            if (_id ? _id->m_value != 0 : std::get<1>(_state.m_text) != nullptr)
            {
                _commands.emplace_back(TextCommand{ _rect, _state.m_style.m_color, _state.m_text });
            }
        }
    }
}
