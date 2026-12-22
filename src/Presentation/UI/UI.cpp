#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Memory.h"
#include "Domain/Std/Text.h"
#include "Domain/Std/Thread.h"
#include "Domain/Std/Values.h"

#include "UI.h"
#include <algorithm>
#include <atomic>
#include <stdexcept>

namespace FlintEngine::UI
{
    StringId Definition::AddString(FlintStd::string text)
    {
        strings.emplace_back(FlintStd::move(text));
        return { static_cast<ui4>(strings.size() - 1) };
    }

    FlintStd::string_view Definition::Get(StringId id) const
    {
        return strings.at(id.value).View();
    }

    si4 Style::PixelHeight(si4 fallback) const
    {
        const auto* _px = FlintStd::get_if<Pixels>(&height);
        return _px && _px->value > 0 ? _px->value : fallback;
    }

    si4 Style::PixelWidth(si4 fallback) const
    {
        const auto* _px = FlintStd::get_if<Pixels>(&width);
        return _px && _px->value > 0 ? _px->value : fallback;
    }

    Rect Tree::BoundsOf(FlintStd::string_view id) const
    {
        const auto _it = m_ids.find(id);
        return _it == m_ids.end() ? Rect{} : Bounds(_it->second);
    }

    si4 Tree::Radius(size index) const
    {
        const auto _it = FlintStd::ranges::lower_bound(m_corners, index, {}, &Corner::index);
        return _it != m_corners.end() && _it->index == index ? _it->radius : 0;
    }

    PaintStyle Tree::StyleOf(FlintStd::string_view id) const
    {
        const auto _it = m_ids.find(id);
        if (_it == m_ids.end())
        {
            return {};
        }
        const auto _index = _it->second.value;
        PaintStyle _paint{ m_states[_index].style, Radius(_index), {} };
        const auto _shadow = FlintStd::ranges::lower_bound(m_shadows, _index, {}, &DropShadow::index);
        if (_shadow != m_shadows.end() && _shadow->index == _index)
        {
            _paint.shadow = _shadow->shadow;
        }
        return _paint;
    }

    Tree::Tree(FlintStd::shared_ptr<const Definition> source)
        : m_source(FlintStd::move(source))
    {
        static FlintStd::atomic<ui8> _next{ 1 };
        m_generation = _next++;
        if (!m_source || m_source->elements.empty())
        {
            throw FlintStd::invalid_argument("Missing root");
        }

        m_states.reserve(m_source->elements.size());
        for (const auto& node : m_source->elements)
        {
            if (m_states.empty() ? node.parent != Index{} : node.parent.value >= m_states.size())
            {
                throw FlintStd::invalid_argument("Invalid parent");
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

            si4 _radius = 0;
            ShadowId _shadow{};
            for (ui4 i = 0; i < node.propertyCount; ++i)
            {
                const auto& _property = m_source->properties.at(node.propertyStart + i);
                const auto& _name = m_source->Get(_property.name);
                const auto& _value = _property.value;
                if (_name == "width" || _name == "height")
                {
                    auto& _axis = _name == "width" ? _style.width : _style.height;
                    if (const auto* _px = FlintStd::get_if<Pixels>(&_value))
                    {
                        _axis = *_px;
                    }
                    else
                    {
                        _axis = FlintStd::get<Percent>(_value);
                    }
                }
                else if (_name == "box-shadow")
                {
                    _shadow = FlintStd::get<ShadowId>(_value);
                }
                else if (_name == "border-radius")
                {
                    _radius = FlintStd::get<Pixels>(_value).value;
                }
                else if (_name == "enabled")
                {
                    _style.enabled = FlintStd::get<bool>(_value);
                }
                else if (_name == "color" || _name == "background")
                {
                    (_name == "color" ? _style.color : _style.background) = FlintStd::get<Color32>(_value);
                }
            }
            if (_shadow.value)
            {
                const auto& _effect = m_source->shadows.at(_shadow.value - 1);
                if (_effect.color.a)
                {
                    m_shadows.push_back({ _index.value, _effect });
                }
            }
            if (_radius)
            {
                m_corners.push_back({ _index.value, _radius });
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
            if (const auto* _px = FlintStd::get_if<Pixels>(&spec))
            {
                return FlintStd::clamp(_px->value, 0, available);
            }
            if (const auto* _percent = FlintStd::get_if<Percent>(&spec))
            {
                return static_cast<si4>(FlintStd::clamp<sf8>(_percent->value, 0, 100) * available / 100);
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
                _extent = FlintStd::min(_extent, _total - _p.offset);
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
                    _layout.free = FlintStd::max(0, _layout.free - _length(_spec, _total));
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
                if (!m_corners.empty())
                {
                    const auto _r = FlintStd::min(static_cast<sf4>(Radius(i - 1)), FlintStd::min(_b.width, _b.height) * 0.5f);
                    const auto _dx = FlintStd::max(0.f, _r - 0.5f - FlintStd::min(x - _b.x, _b.x + _b.width - x - 1));
                    const auto _dy = FlintStd::max(0.f, _r - 0.5f - FlintStd::min(y - _b.y, _b.y + _b.height - y - 1));
                    if (_dx * _dx + _dy * _dy > _r * _r)
                    {
                        continue;
                    }
                }
                return Handle({ static_cast<ui4>(i - 1) });
            }
        }
        return {};
    }

    void DrawCommandBuffer::Clear()
    {
        rectangles.clear();
        labels.clear();
        labelOptions.clear();
        corners.clear();
        shadows.clear();
    }

    void DrawCommandBuffer::Append(DrawCommandBuffer&& other)
    {
        const auto _base = rectangles.size();
        rectangles.insert(rectangles.end(), other.rectangles.begin(), other.rectangles.end());
        for (auto option : other.labelOptions)
        {
            option.index += labels.size();
            labelOptions.push_back(option);
        }
        for (auto& label : other.labels)
        {
            label.before += _base;
            labels.push_back(FlintStd::move(label));
        }
        for (auto corner : other.corners)
        {
            corner.index += _base;
            corners.push_back(corner);
        }
        for (auto shadow : other.shadows)
        {
            shadow.index += _base;
            shadows.push_back(shadow);
        }
        other.Clear();
    }

    void DrawCommandBuffer::AddLabel(TextCommand label, Rect clip, bool vertical)
    {
        labelOptions.push_back({ labels.size(), clip, vertical });
        AddLabel(FlintStd::move(label));
    }

    void DrawCommandBuffer::AddLabel(TextCommand label)
    {
        labels.push_back({ FlintStd::move(label), rectangles.size() });
    }

    void DrawCommandBuffer::Add(Rect bounds, const PaintStyle& style, Text text, bool selected)
    {
        if (style.shadow && style.shadow->color.a && bounds.width > 0 && bounds.height > 0)
        {
            shadows.push_back({ rectangles.size(), *style.shadow });
        }
        if (style.radius > 0 && bounds.width > 0 && bounds.height > 0)
        {
            corners.push_back({ rectangles.size(), style.radius });
        }
        Add(bounds, static_cast<const Style&>(style), FlintStd::move(text), selected);
    }

    void DrawCommandBuffer::Add(Rect bounds, const Style& style, Text text, bool selected)
    {
        if (bounds.width <= 0 || bounds.height <= 0)
        {
            return;
        }
        rectangles.emplace_back(DrawRectangle{ bounds, selected ? Color32{ 36, 88, 100, 255 } : style.background });
        const auto* _id = FlintStd::get_if<StringId>(&text);
        if (_id ? _id->value != 0 : FlintStd::get<1>(text) != nullptr)
        {
            AddLabel(TextCommand{ bounds, style.color, FlintStd::move(text) });
        }
    }

    void Tree::Emit(DrawCommandBuffer& buffer) const
    {
        buffer.Clear();
        buffer.source = m_source;
        buffer.rectangles.reserve(m_states.size());
        auto _corner = m_corners.begin();
        auto _shadow = m_shadows.begin();
        for (ui4 i = 0; i < m_states.size(); ++i)
        {
            const auto& _state = m_states[i];
            const auto _rect = m_layouts[i].bounds;
            if (_corner != m_corners.end() && _corner->index == i)
            {
                if (_rect.width > 0 && _rect.height > 0)
                {
                    buffer.corners.push_back({ buffer.rectangles.size(), _corner->radius });
                }
                ++_corner;
            }
            if (_shadow != m_shadows.end() && _shadow->index == i)
            {
                if (_rect.width > 0 && _rect.height > 0)
                {
                    buffer.shadows.push_back({ buffer.rectangles.size(), _shadow->shadow });
                }
                ++_shadow;
            }
            buffer.Add(_rect, _state.style, _state.text, _state.selected);
        }
    }
}
