#include "EditorRenderer.h"
#include "EditorFont.h"
#include "Infrastructure/GL/Material.h"
#include "Infrastructure/GL/RenderContext.h"
#include "Infrastructure/GL/Renderer2D.h"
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
        RenderContext m_context;
        EditorFont m_font;
        HDC m_dc{};
        HBITMAP m_bitmap{};
        void* m_pixels{};
        TextureHandle m_atlas = TextureHandle::None;
        std::map<std::pair<std::string, si4>, Rect> m_labels;
        si4 m_x = 1, m_y = 0, m_rowHeight = 1;
        bool m_dirty = true;
        std::vector<MaskVertex> m_vertices;
        std::vector<ui4> m_indices;
        std::wstring m_wide;

        explicit State(HWND window)
            : m_context(window)
        {
            // NOTE: GDI only rasterizes monochrome text masks. Vulkan owns the window surface.
            BITMAPINFO _info{};
            _info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            _info.bmiHeader.biWidth = width;
            _info.bmiHeader.biHeight = -height;
            _info.bmiHeader.biPlanes = 1;
            _info.bmiHeader.biBitCount = 32;
            m_dc = CreateCompatibleDC(nullptr);
            if (!m_dc)
            {
                throw std::runtime_error("Cannot create font context");
            }
            m_bitmap = CreateDIBSection(m_dc, &_info, DIB_RGB_COLORS, &m_pixels, nullptr, 0);
            if (!m_bitmap || !SelectObject(m_dc, m_bitmap))
            {
                DeleteDC(m_dc);
                if (m_bitmap)
                {
                    DeleteObject(m_bitmap);
                }
                throw std::runtime_error("Cannot create font atlas");
            }
            m_font.Select(m_dc);
            SetTextColor(m_dc, RGB(255, 255, 255));
            SetBkMode(m_dc, TRANSPARENT);
            ResetAtlas();
        }

        ~State()
        {
            DeleteDC(m_dc);
            DeleteObject(m_bitmap);
        }

        void ResetAtlas()
        {
            m_labels.clear();
            m_x = 1;
            m_y = 0;
            m_rowHeight = 1;
            PatBlt(m_dc, 0, 0, width, height, BLACKNESS);
            // NOTE: Solid quads sample the reserved white texel.
            SetPixelV(m_dc, 0, 0, RGB(255, 255, 255));
            m_dirty = true;
        }

        void Quad(Rect bounds, Color32 color, Rect mask)
        {
            const auto _base = static_cast<ui4>(m_vertices.size());
            const Color01 _tint(color);
            const auto _left = static_cast<sf4>(bounds.m_x);
            const auto _top = static_cast<sf4>(bounds.m_y);
            const auto _right = _left + bounds.m_width;
            const auto _bottom = _top + bounds.m_height;
            const auto _u = (mask.m_x + (mask.m_width ? 0.f : 0.5f)) / width;
            const auto _v = (mask.m_y + (mask.m_height ? 0.f : 0.5f)) / height;
            const auto _uEnd = _u + static_cast<sf4>(mask.m_width) / width;
            const auto _vEnd = _v + static_cast<sf4>(mask.m_height) / height;
            m_vertices.push_back({ { _left, _top }, _tint, { _u, _v } });
            m_vertices.push_back({ { _right, _top }, _tint, { _uEnd, _v } });
            m_vertices.push_back({ { _right, _bottom }, _tint, { _uEnd, _vEnd } });
            m_vertices.push_back({ { _left, _bottom }, _tint, { _u, _vEnd } });
            m_indices.insert(m_indices.end(), { _base, _base + 1, _base + 2, _base, _base + 2, _base + 3 });
        }

        bool Label(const TextCommand& item, const Definition& source)
        {
            const auto& _b = item.m_bounds;
            if (_b.m_width <= 24 || _b.m_height <= 0)
            {
                return true;
            }
            const auto* _id = std::get_if<StringId>(&item.m_text);
            const auto& _text = _id ? source.Get(*_id) : *std::get<1>(item.m_text);
            if (_text.empty())
            {
                return true;
            }

            const auto _limit = std::min(width, _b.m_width - 12);
            auto _key = std::make_pair(_text, 0);
            auto _found = m_labels.find(_key);
            if (_found == m_labels.end() || _found->second.m_width > _limit)
            {
                _key.second = _limit;
                _found = m_labels.find(_key);
            }
            if (_found == m_labels.end())
            {
                m_wide.resize(_text.size());
                const auto _count = MultiByteToWideChar(CP_UTF8, 0, _text.data(), static_cast<int>(_text.size()),
                                                        m_wide.data(), static_cast<int>(m_wide.size()));
                SIZE _size{};
                if (!_count || !GetTextExtentPoint32W(m_dc, m_wide.data(), _count, &_size))
                {
                    throw std::runtime_error("Cannot measure UI text");
                }
                if (_size.cx <= _limit)
                {
                    _key.second = 0;
                }
                const auto _w = std::min(_limit, static_cast<si4>(_size.cx));
                const auto _h = static_cast<si4>(_size.cy);
                if (m_x + _w > width)
                {
                    m_x = 0;
                    m_y += m_rowHeight;
                    m_rowHeight = 0;
                }
                if (m_y + _h > height)
                {
                    return false;
                }
                RECT _clip{ m_x, m_y, m_x + _w, m_y + _h };
                DrawTextW(m_dc, m_wide.data(), _count, &_clip, DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
                _found = m_labels.emplace(std::move(_key), Rect{ m_x, m_y, _w, _h }).first;
                m_x += _w;
                m_rowHeight = std::max(m_rowHeight, _h);
                m_dirty = true;
            }
            auto _mask = _found->second;
            _mask.m_y += std::max(0, (_mask.m_height - _b.m_height) / 2);
            _mask.m_height = std::min(_mask.m_height, _b.m_height);
            Quad({ _b.m_x + 12, _b.m_y + (_b.m_height - _mask.m_height) / 2, _mask.m_width, _mask.m_height },
                 item.m_color, _mask);
            return true;
        }

        bool Build(const DrawCommandBuffer& buffer)
        {
            m_vertices.clear();
            m_indices.clear();
            for (const auto& command : buffer.m_commands)
            {
                if (const auto* _rect = std::get_if<DrawRectangle>(&command))
                {
                    Quad(_rect->m_bounds, _rect->m_color, {});
                }
                else if (!Label(std::get<TextCommand>(command), *buffer.m_source))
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
            if (m_dirty)
            {
                GdiFlush();
                const auto _next =
                    m_context.CreateTexture(width, height, { static_cast<const Color32*>(m_pixels), width * height });
                if (m_atlas != TextureHandle::None)
                {
                    m_context.DestroyTexture(m_atlas);
                }
                m_atlas = _next;
                m_dirty = false;
            }

            const MaskBatch _batch{ m_atlas, m_vertices, m_indices };
            return m_context.Render(Color01(Color32{ 15, 18, 23, 255 }), {}, CompositeEffect::Copy, {}, nullptr,
                                    nullptr, {}, nullptr, &_batch);
        }
    };

    EditorRenderer::EditorRenderer(HWND window)
        : m_state(std::make_unique<State>(window))
    {
    }

    EditorRenderer::~EditorRenderer() = default;

    bool EditorRenderer::Draw(HDC, const DrawCommandBuffer& buffer)
    {
        return m_state->Draw(buffer);
    }
}
