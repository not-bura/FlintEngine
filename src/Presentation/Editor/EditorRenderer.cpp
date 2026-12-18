#include "EditorRenderer.h"
#include <algorithm>
#include <map>
#include <stdexcept>

namespace FlintEngine::Editor
{
    using namespace UI;

    struct EditorRenderer::State
    {
        static constexpr si4 width = 1024;
        static constexpr si4 height = 512;
        std::unique_ptr<Surface> surface;
        std::unique_ptr<TextRasterizer> text;
        std::vector<Color32> pixels;
        std::map<std::pair<UTF8Text, si4>, Rect> labels;
        si4 x = 1, y = 0, rowHeight = 1;
        bool dirty = true;
        std::vector<MaskVertex> vertices;
        std::vector<ui4> indices;

        State(std::unique_ptr<Surface> surface, std::unique_ptr<TextRasterizer> text)
            : surface(std::move(surface))
            , text(std::move(text))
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
            indices.insert(indices.end(), { _base, _base + 1, _base + 2, _base, _base + 2, _base + 3 });
        }

        bool Label(const TextCommand& item, const Definition& source)
        {
            auto _b = item.bounds;
            if (item.vertical)
            {
                std::swap(_b.width, _b.height);
            }
            if (_b.width <= 24 || _b.height <= 0)
            {
                return true;
            }
            const auto* _id = std::get_if<StringId>(&item.text);
            const auto& _text = _id ? source.strings.at(_id->value) : *std::get<1>(item.text);
            if (_text.Empty())
            {
                return true;
            }

            const auto _limit = std::min(width, _b.width - 12);
            auto _key = std::make_pair(_text, 0);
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
                    _mask.coverage.size() != static_cast<size_t>(_w * _h))
                {
                    throw std::runtime_error("Invalid text mask dimensions");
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
                _found = labels.emplace(std::move(_key), Rect{ x, y, _w, _h }).first;
                x += _w;
                rowHeight = std::max(rowHeight, _h);
                dirty = true;
            }
            auto _mask = _found->second;
            _mask.y += std::max(0, (_mask.height - _b.height) / 2);
            _mask.height = std::min(_mask.height, _b.height);
            const auto _offset = (_b.height - _mask.height) / 2;
            if (item.vertical)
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
                if (item.clip)
                {
                    const auto _skip = std::max(0, item.clip->x - _x);
                    _x += _skip;
                    _mask.x += _skip;
                    _mask.width = std::min(_mask.width - _skip, item.clip->x + item.clip->width - _x);
                    if (_mask.width <= 0)
                    {
                        return true;
                    }
                }
                Quad({ _x, _b.y + _offset, _mask.width, _mask.height }, item.color, _mask);
            }
            return true;
        }

        bool Build(const DrawCommandBuffer& buffer)
        {
            vertices.clear();
            indices.clear();
            for (const auto& command : buffer.commands)
            {
                if (const auto* _rect = std::get_if<DrawRectangle>(&command))
                {
                    Quad(_rect->bounds, _rect->color, {});
                }
                else if (!Label(std::get<TextCommand>(command), *buffer.source))
                {
                    return false;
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
                    throw std::runtime_error("UI text exceeds the font atlas capacity");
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

    EditorRenderer::EditorRenderer(std::unique_ptr<Surface> surface, std::unique_ptr<TextRasterizer> text)
        : m_state(std::make_unique<State>(std::move(surface), std::move(text)))
    {
    }

    EditorRenderer::~EditorRenderer() = default;

    bool EditorRenderer::Draw(const DrawCommandBuffer& buffer)
    {
        return m_state->Draw(buffer);
    }
}
