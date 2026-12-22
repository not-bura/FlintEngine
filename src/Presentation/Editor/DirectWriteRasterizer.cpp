#include "Domain/Type.h"
#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Math.h"
#include "Domain/Std/Memory.h"
#include "Domain/Std/Text.h"

#include "Win32Renderer.h"
#include "Win32Text.h"
#include <dwrite.h>
#include <wrl/client.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace FlintEngine::Editor
{
    using Microsoft::WRL::ComPtr;

    static void Check(HRESULT result)
    {
        if (FAILED(result))
        {
            throw FlintStd::runtime_error("DirectWrite text processing failed");
        }
    }

    // NOTE: The layout owns shaping, font fallback and trimming. Only coverage enters the GPU atlas.
    class GlyphSink final : public IDWriteTextRenderer
    {
    private:
        IDWriteFactory& m_factory;
        TextMask& m_mask;

    public:
        GlyphSink(IDWriteFactory& factory, TextMask& mask)
            : m_factory(factory)
            , m_mask(mask)
        {
        }

        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** object) override
        {
            if (id == __uuidof(IUnknown) || id == __uuidof(IDWritePixelSnapping) || id == __uuidof(IDWriteTextRenderer))
            {
                *object = static_cast<IDWriteTextRenderer*>(this);
                AddRef();
                return S_OK;
            }
            *object = nullptr;
            return E_NOINTERFACE;
        }

        // NOTE: This synchronous callback lives on the stack for the duration of layout.Draw.
        ULONG STDMETHODCALLTYPE AddRef() override
        {
            return 1;
        }

        ULONG STDMETHODCALLTYPE Release() override
        {
            return 1;
        }

        HRESULT STDMETHODCALLTYPE IsPixelSnappingDisabled(void*, BOOL* disabled) override
        {
            *disabled = FALSE;
            return S_OK;
        }

        HRESULT STDMETHODCALLTYPE GetCurrentTransform(void*, DWRITE_MATRIX* matrix) override
        {
            *matrix = { 1, 0, 0, 1, 0, 0 };
            return S_OK;
        }

        HRESULT STDMETHODCALLTYPE GetPixelsPerDip(void*, FLOAT* scale) override
        {
            *scale = 1;
            return S_OK;
        }

        HRESULT STDMETHODCALLTYPE DrawGlyphRun(void*, FLOAT x, FLOAT y, DWRITE_MEASURING_MODE mode,
                                               const DWRITE_GLYPH_RUN* run, const DWRITE_GLYPH_RUN_DESCRIPTION*,
                                               IUnknown*) override
        {
            ComPtr<IDWriteGlyphRunAnalysis> _analysis;
            auto _result = m_factory.CreateGlyphRunAnalysis(run, 1, nullptr, DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC,
                                                            mode, x, y, &_analysis);
            if (FAILED(_result))
            {
                return _result;
            }
            const RECT _area{ 0, 0, m_mask.width, m_mask.height };
            auto _rgb = FlintEngine::List<ui1>::WithSize(m_mask.coverage.size() * 3);
            _result = _analysis->CreateAlphaTexture(DWRITE_TEXTURE_CLEARTYPE_3x1, &_area, _rgb.data(),
                                                    static_cast<ui4>(_rgb.size()));
            if (FAILED(_result))
            {
                return _result;
            }
            for (::size i = 0; i < m_mask.coverage.size(); ++i)
            {
                const auto _alpha = static_cast<ui1>((_rgb[3 * i] + _rgb[3 * i + 1] + _rgb[3 * i + 2]) / 3);
                m_mask.coverage[i] = FlintStd::max(m_mask.coverage[i], _alpha);
            }
            return S_OK;
        }

        HRESULT STDMETHODCALLTYPE DrawInlineObject(void* context, FLOAT x, FLOAT y, IDWriteInlineObject* object,
                                                   BOOL sideways, BOOL rtl, IUnknown* effect) override
        {
            return object->Draw(context, this, x, y, sideways, rtl, effect);
        }

        HRESULT STDMETHODCALLTYPE DrawUnderline(void*, FLOAT, FLOAT, const DWRITE_UNDERLINE*, IUnknown*) override
        {
            return E_NOTIMPL;
        }

        HRESULT STDMETHODCALLTYPE DrawStrikethrough(void*, FLOAT, FLOAT, const DWRITE_STRIKETHROUGH*,
                                                    IUnknown*) override
        {
            return E_NOTIMPL;
        }
    };

    class DirectWriteRasterizer final : public TextRasterizer
    {
    private:
        ComPtr<IDWriteFactory> m_factory;
        ComPtr<IDWriteTextFormat> m_format;

    public:
        DirectWriteRasterizer()
        {
            Check(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                      reinterpret_cast<IUnknown**>(m_factory.GetAddressOf())));
            NONCLIENTMETRICSW _metrics{ sizeof(NONCLIENTMETRICSW) };
            const bool _system = SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(_metrics), &_metrics, 0);
            const auto& _font = _metrics.lfMenuFont;
            Check(m_factory->CreateTextFormat(
                _system ? _font.lfFaceName : L"Segoe UI", nullptr, DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STYLE_NORMAL,
                DWRITE_FONT_STRETCH_NORMAL, _system ? static_cast<sf4>(FlintStd::abs(_font.lfHeight)) : 13.f, L"",
                &m_format));
            Check(m_format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP));
            ComPtr<IDWriteInlineObject> _ellipsis;
            Check(m_factory->CreateEllipsisTrimmingSign(m_format.Get(), &_ellipsis));
            const DWRITE_TRIMMING _trim{ DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0 };
            Check(m_format->SetTrimming(&_trim, _ellipsis.Get()));
        }

        TextMask Rasterize(FlintStd::string_view text, si4 limit) override
        {
            auto _wide = ToWide(text);
            const auto _count = static_cast<ui4>(_wide.size());
            FlintStd::replace(_wide.begin(), _wide.end(), L'\n', L' ');
            FlintStd::replace(_wide.begin(), _wide.end(), L'\r', L' ');
            ComPtr<IDWriteTextLayout> _layout;
            Check(m_factory->CreateTextLayout(_wide.data(), _count, m_format.Get(), static_cast<sf4>(limit), 512,
                                              &_layout));
            DWRITE_TEXT_METRICS _metrics{};
            Check(_layout->GetMetrics(&_metrics));
            DWRITE_LINE_METRICS _line{};
            UINT32 _lines{};
            Check(_layout->GetLineMetrics(&_line, 1, &_lines));
            const auto _width = FlintStd::clamp(static_cast<si4>(FlintStd::ceil(_metrics.width)) + 1, 1, limit);
            const auto _height = FlintStd::max(1, static_cast<si4>(FlintStd::ceil(_metrics.height)));
            TextMask _mask{ _width, _height, _line.isTrimmed != FALSE, FlintEngine::List<ui1>::WithSize(_width * _height) };
            GlyphSink _sink(*m_factory.Get(), _mask);
            Check(_layout->Draw(nullptr, &_sink, 0, 0));
            return _mask;
        }
    };

    FlintStd::unique_ptr<TextRasterizer> CreateDirectWriteRasterizer()
    {
        return FlintStd::make_unique<DirectWriteRasterizer>();
    }
}
