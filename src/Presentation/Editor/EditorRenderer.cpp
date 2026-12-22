#include "Domain/Type.h"
#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Math.h"
#include "Domain/Std/Memory.h"
#include "Domain/Std/Values.h"

#include "EditorRenderer.h"
#include <algorithm>
#include <map>
#include <cmath>
#include <stdexcept>

namespace FlintEngine::Editor
{
    using namespace UI;

    struct EditorRenderer::State
    {
        static constexpr si4 width = 1024;
        static constexpr si4 height = 512;
        FlintStd::unique_ptr<Surface> surface;
        FlintStd::unique_ptr<TextRasterizer> text;
        FlintEngine::List<Color32> pixels;
        FlintStd::map<FlintStd::pair<UTF8Text, si4>, Rect> labels;
        si4 x = 1, y = 0, rowHeight = 1;
        bool dirty = true;
        FlintEngine::List<MaskVertex> vertices;
        FlintEngine::List<ui4> indices;
        bool quadsOnly = true;

        void QuadIndices(ui4 base)
        {
            indices.insert(indices.end(), { base, base + 1, base + 2, base, base + 2, base + 3 });
        }

        void Solid(const DrawRectangle& item)
        {
            const auto& _b = item.bounds;
            const Color01 _tint(item.color);
            const auto _x = static_cast<sf4>(_b.x);
            const auto _y = static_cast<sf4>(_b.y);
            constexpr Point2D _uv{ 0.5f / width, 0.5f / height };
            if (!quadsOnly)
            {
                QuadIndices(static_cast<ui4>(vertices.size()));
            }
            vertices.push_back({ { _x, _y }, _tint, _uv });
            vertices.push_back({ { _x + _b.width, _y }, _tint, _uv });
            vertices.push_back({ { _x + _b.width, _y + _b.height }, _tint, _uv });
            vertices.push_back({ { _x, _y + _b.height }, _tint, _uv });
        }

        State(FlintStd::unique_ptr<Surface> surface, FlintStd::unique_ptr<TextRasterizer> text)
            : surface(FlintStd::move(surface))
            , text(FlintStd::move(text))
        {
            ResetAtlas();
        }

        void ResetAtlas()
        {
            labels.clear();
            x = 1;
            y = 0;
            rowHeight = 1;
            pixels.assign(width * height, Color32{ 0, 0, 0, 255 });
            // NOTE: Solid quads sample the reserved white texel.
            pixels.front() = { 255, 255, 255, 255 };
            dirty = true;
        }

        void Quad(Rect bounds, Color32 color, Rect mask)
        {
            const auto _base = static_cast<ui4>(vertices.size());
            const Color01 _tint(color);
            const auto _left = static_cast<sf4>(bounds.x);
            const auto _top = static_cast<sf4>(bounds.y);
            const auto _right = _left + bounds.width;
            const auto _bottom = _top + bounds.height;
            const auto _u = (mask.x + (mask.width ? 0.f : 0.5f)) / width;
            const auto _v = (mask.y + (mask.height ? 0.f : 0.5f)) / height;
            const auto _uEnd = _u + static_cast<sf4>(mask.width) / width;
            const auto _vEnd = _v + static_cast<sf4>(mask.height) / height;
            vertices.push_back({ { _left, _top }, _tint, { _u, _v } });
            vertices.push_back({ { _right, _top }, _tint, { _uEnd, _v } });
            vertices.push_back({ { _right, _bottom }, _tint, { _uEnd, _vEnd } });
            vertices.push_back({ { _left, _bottom }, _tint, { _u, _vEnd } });
            if (!quadsOnly)
            {
                QuadIndices(_base);
            }
        }

        bool Label(const TextCommand& item, const Definition& source, const LabelOptions* options)
        {
            auto _b = item.bounds;
            if (options && options->vertical)
            {
                FlintStd::swap(_b.width, _b.height);
            }
            if (_b.width <= 24 || _b.height <= 0)
            {
                return true;
            }
            const auto* _id = FlintStd::get_if<StringId>(&item.text);
            const auto& _text = _id ? source.strings.at(_id->value) : *FlintStd::get<1>(item.text);
            if (_text.Empty())
            {
                return true;
            }

            const auto _limit = FlintStd::min(width, _b.width - 12);
            auto _key = FlintStd::make_pair(_text, 0);
            auto _found = labels.find(_key);
            if (_found == labels.end() || _found->second.width > _limit)
            {
                _key.second = _limit;
                _found = labels.find(_key);
            }
            if (_found == labels.end())
            {
                const auto _mask = text->Rasterize(_text.View(), _limit);
                const auto _w = _mask.width;
                const auto _h = _mask.height;
                if (_w <= 0 || _w > _limit || _h <= 0 || _h > height ||
                    _mask.coverage.size() != static_cast<::size>(_w * _h))
                {
                    throw FlintStd::runtime_error("Invalid text mask dimensions");
                }
                if (!_mask.trimmed)
                {
                    _key.second = 0;
                }
                if (x + _w > width)
                {
                    x = 0;
                    y += rowHeight;
                    rowHeight = 0;
                }
                if (y + _h > height)
                {
                    return false;
                }
                for (si4 row = 0; row < _h; ++row)
                {
                    for (si4 column = 0; column < _w; ++column)
                    {
                        const auto _a = _mask.coverage[row * _w + column];
                        pixels[(y + row) * width + x + column] = { _a, _a, _a, 255 };
                    }
                }
                _found = labels.emplace(FlintStd::move(_key), Rect{ x, y, _w, _h }).first;
                x += _w;
                rowHeight = FlintStd::max(rowHeight, _h);
                dirty = true;
            }
            auto _mask = _found->second;
            _mask.y += FlintStd::max(0, (_mask.height - _b.height) / 2);
            _mask.height = FlintStd::min(_mask.height, _b.height);
            const auto _offset = (_b.height - _mask.height) / 2;
            if (options && options->vertical)
            {
                Quad({ _b.x + _offset, _b.y + 12, _mask.height, _mask.width }, item.color, _mask);
                // NOTE: Rotate the atlas coordinates clockwise without rasterizing a second label.
                const auto _last = vertices.back().uv;
                for (size i = vertices.size() - 1; i > vertices.size() - 4; --i)
                {
                    vertices[i].uv = vertices[i - 1].uv;
                }
                vertices[vertices.size() - 4].uv = _last;
            }
            else
            {
                auto _x = _b.x + 12;
                if (options)
                {
                    const auto _skip = FlintStd::max(0, options->clip.x - _x);
                    _x += _skip;
                    _mask.x += _skip;
                    _mask.width = FlintStd::min(_mask.width - _skip, options->clip.x + options->clip.width - _x);
                    if (_mask.width <= 0)
                    {
                        return true;
                    }
                }
                Quad({ _x, _b.y + _offset, _mask.width, _mask.height }, item.color, _mask);
            }
            return true;
        }

        void Rounded(const DrawRectangle& item, si4 radius, const Shadow* shadow = nullptr)
        {
            const auto& _b = item.bounds;
            const auto _r = FlintStd::min(static_cast<sf4>(radius), FlintStd::min(_b.width, _b.height) * 0.5f);
            const auto _base = static_cast<ui4>(vertices.size());
            const auto _color = shadow ? shadow->color : item.color;
            const Color01 _tint(_color);
            const auto _blur = shadow ? static_cast<sf4>(shadow->blur) : 0.f;
            const auto _x = static_cast<sf4>(_b.x) + (shadow ? shadow->x : 0);
            const auto _y = static_cast<sf4>(_b.y) + (shadow ? shadow->y : 0);
            const auto _steps = FlintStd::clamp(static_cast<ui4>(FlintStd::ceil(FlintStd::sqrt(_r + _blur))), 2u, 32u);
            const auto _angle = 1.570796327f / _steps;
            const auto _cos = FlintStd::cos(_angle);
            const auto _sin = FlintStd::sin(_angle);
            // NOTE: A convex fan uses the same white texel and batch as solid quads.
            sf4 _dx = 0, _dy = -1;
            const ui4 _stride = _blur > 0 ? 2 : 1;
            for (ui4 corner = 0; corner < 4; ++corner)
            {
                const auto _cx = _x + (corner < 2 ? _b.width - _r : _r);
                const auto _cy = _y + (corner == 1 || corner == 2 ? _b.height - _r : _r);
                for (ui4 step = 0; step <= _steps; ++step)
                {
                    const auto _index = static_cast<ui4>(vertices.size());
                    constexpr Point2D _uv{ 0.5f / width, 0.5f / height };
                    vertices.push_back({ { _cx + _dx * _r, _cy + _dy * _r }, _tint, _uv });
                    if (_index >= _base + 2 * _stride)
                    {
                        indices.insert(indices.end(), { _base, _index - _stride, _index });
                    }
                    if (_blur > 0)
                    {
                        // NOTE: Interpolate coverage across a single outer ring in the same batch.
                        const auto _outer = _r + _blur;
                        vertices.push_back({ { _cx + _dx * _outer, _cy + _dy * _outer }, Color01(_color.ToColor24(), 0.f), _uv });
                        const auto _next = _index + 2 == _base + 8 * (_steps + 1) ? _base : _index + 2;
                        indices.insert(indices.end(), { _index, _index + 1, _next + 1, _index, _next + 1, _next });
                    }
                    if (step < _steps)
                    {
                        const auto _next = _dx * _cos - _dy * _sin;
                        _dy = _dx * _sin + _dy * _cos;
                        _dx = _next;
                    }
                }
            }
        }

        bool Build(const DrawCommandBuffer& buffer)
        {
            vertices.clear();
            // NOTE: All quads share the same index pattern across frames, including labels.
            if (!quadsOnly || !buffer.corners.empty() || !buffer.shadows.empty())
            {
                indices.clear();
            }
            quadsOnly = buffer.corners.empty() && buffer.shadows.empty();
            vertices.reserve(buffer.Count() * 4);
            indices.reserve(buffer.Count() * 6);
            size _index = 0;
            auto _corner = buffer.corners.begin();
            auto _shadow = buffer.shadows.begin();
            const auto _fill = [&](size end)
            {
                while (_index < end)
                {
                    auto _stop = _corner == buffer.corners.end() ? end : FlintStd::min(end, _corner->index);
                    if (_shadow != buffer.shadows.end())
                    {
                        _stop = FlintStd::min(_stop, _shadow->index);
                    }
                    while (_index < _stop)
                    {
                        const auto& _rect = buffer.rectangles[_index++];
                        if (_rect.color.a)
                        {
                            Solid(_rect);
                        }
                    }
                    if (_index < end)
                    {
                        const auto& _rect = buffer.rectangles[_index];
                        const auto _radius = _corner != buffer.corners.end() && _corner->index == _index ? _corner++->radius : 0;
                        if (_shadow != buffer.shadows.end() && _shadow->index == _index)
                        {
                            Rounded(_rect, _radius, &_shadow++->shadow);
                        }
                        if (!_rect.color.a)
                        {
                            ++_index;
                            continue;
                        }
                        if (_radius)
                        {
                            Rounded(_rect, _radius);
                        }
                        else
                        {
                            Solid(_rect);
                        }
                        ++_index;
                    }
                }
            };
            auto _option = buffer.labelOptions.begin();
            for (size i = 0; i < buffer.labels.size(); ++i)
            {
                const auto& _label = buffer.labels[i];
                _fill(_label.before);
                const auto* _options = _option != buffer.labelOptions.end() && _option->index == i ? &*_option++ : nullptr;
                if (!Label(_label, *buffer.source, _options))
                {
                    return false;
                }
            }
            _fill(buffer.rectangles.size());
            if (quadsOnly)
            {
                const auto _count = vertices.size() / 4 * 6;
                if (indices.size() > _count)
                {
                    indices.resize(_count);
                }
                while (indices.size() < _count)
                {
                    QuadIndices(static_cast<ui4>(indices.size() / 6 * 4));
                }
            }
            return true;
        }

        bool Draw(const DrawCommandBuffer& buffer)
        {
            if (!Build(buffer))
            {
                ResetAtlas();
                if (!Build(buffer))
                {
                    throw FlintStd::runtime_error("UI text exceeds the font atlas capacity");
                }
            }
            if (dirty)
            {
                surface->UpdateAtlas(width, height, pixels);
                dirty = false;
            }
            return surface->Present(vertices, indices);
        }
    };

    EditorRenderer::EditorRenderer(FlintStd::unique_ptr<Surface> surface, FlintStd::unique_ptr<TextRasterizer> text)
        : m_state(FlintStd::make_unique<State>(FlintStd::move(surface), FlintStd::move(text)))
    {
    }

    EditorRenderer::~EditorRenderer() = default;

    bool EditorRenderer::Draw(const DrawCommandBuffer& buffer)
    {
        return m_state->Draw(buffer);
    }
}
