#pragma once
#include <windows.h>

namespace FlintEngine::Editor
{
    class EditorFont
    {
        HFONT m_font{};

    public:
        EditorFont()
        {
            NONCLIENTMETRICSW _metrics{ sizeof(NONCLIENTMETRICSW) };
            if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(_metrics), &_metrics, 0))
            {
                // NOTE: A single coverage channel works on both the GDI surface and the Vulkan atlas.
                _metrics.lfMenuFont.lfQuality = ANTIALIASED_QUALITY;
                m_font = CreateFontIndirectW(&_metrics.lfMenuFont);
            }
        }

        EditorFont(const EditorFont&) = delete;
        EditorFont& operator=(const EditorFont&) = delete;

        ~EditorFont()
        {
            if (m_font)
            {
                DeleteObject(m_font);
            }
        }

        void Select(HDC dc) const
        {
            SelectObject(dc, m_font ? m_font : GetStockObject(DEFAULT_GUI_FONT));
        }
    };
}
