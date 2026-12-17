#include "EditorRenderer.h"
#include "EditorFont.h"
#include <stdexcept>

namespace FlintEngine::Editor
{
    using namespace UI;

    struct EditorRenderer::State
    {
        HWND m_window;
        EditorFont m_font;
        HDC m_dc;
        HBITMAP m_bitmap{};
        LONG m_width = 0, m_height = 0;

        explicit State(HWND window)
            : m_window(window)
            , m_dc(CreateCompatibleDC(nullptr))
        {
            if (!m_dc)
            {
                throw std::runtime_error("Cannot create GDI context");
            }
            m_font.Select(m_dc);
            SetBkMode(m_dc, TRANSPARENT);
        }

        ~State()
        {
            DeleteDC(m_dc);
            if (m_bitmap)
            {
                DeleteObject(m_bitmap);
            }
        }

        void Resize(HDC screen, RECT bounds)
        {
            if (m_width == bounds.right && m_height == bounds.bottom)
            {
                return;
            }
            const auto _next = CreateCompatibleBitmap(screen, bounds.right, bounds.bottom);
            if (!_next)
            {
                throw std::runtime_error("Cannot allocate GDI back buffer");
            }
            SelectObject(m_dc, _next);
            if (m_bitmap)
            {
                DeleteObject(m_bitmap);
            }
            m_bitmap = _next;
            m_width = bounds.right;
            m_height = bounds.bottom;
        }
    };

    EditorRenderer::EditorRenderer(HWND window)
        : m_state(std::make_unique<State>(window))
    {
    }

    EditorRenderer::~EditorRenderer() = default;

    bool EditorRenderer::Draw(HDC screen, const DrawCommandBuffer& buffer)
    {
        RECT _client{};
        GetClientRect(m_state->m_window, &_client);
        if (!_client.right || !_client.bottom)
        {
            return false;
        }
        m_state->Resize(screen, _client);
        const auto _dc = m_state->m_dc;
        const auto _fill = [&](RECT rect, COLORREF color)
        {
            SetDCBrushColor(_dc, color);
            FillRect(_dc, &rect, static_cast<HBRUSH>(GetStockObject(DC_BRUSH)));
        };
        _fill(_client, RGB(15, 18, 23));
        std::wstring _wide;
        for (const auto& command : buffer.m_commands)
        {
            std::visit(
                [&](const auto& item)
                {
                    const auto& _b = item.m_bounds;
                    const auto& _c = item.m_color;
                    const auto _color = RGB(_c.m_r, _c.m_g, _c.m_b);
                    RECT _r{ _b.m_x, _b.m_y, _b.m_x + _b.m_width, _b.m_y + _b.m_height };
                    if constexpr (std::is_same_v<std::decay_t<decltype(item)>, DrawRectangle>)
                    {
                        _fill(_r, _color);
                    }
                    else if (_b.m_width > 24)
                    {
                        _r.left += 12;
                        SetTextColor(_dc, _color);
                        const auto* _id = std::get_if<StringId>(&item.m_text);
                        const auto& _text = _id ? buffer.m_source->Get(*_id) : *std::get<1>(item.m_text);
                        _wide.resize(_text.size());
                        const auto _count =
                            MultiByteToWideChar(CP_UTF8, 0, _text.data(), static_cast<int>(_text.size()), _wide.data(),
                                                static_cast<int>(_wide.size()));
                        DrawTextW(_dc, _wide.data(), _count, &_r,
                                  DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
                    }
                },
                command);
        }

        return BitBlt(screen, 0, 0, _client.right, _client.bottom, _dc, 0, 0, SRCCOPY) != FALSE;
    }
}
