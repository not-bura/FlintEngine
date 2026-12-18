#pragma once
#include "Domain/Type.h"

namespace FlintEngine
{
    namespace ColorDetail
    {
        // NOTE: Byte inputs already guarantee a normalized result.
        constexpr float Normalize(ui1 value) noexcept
        {
            return value / 255.f;
        }

        constexpr float Saturate(float value) noexcept
        {
            return value > 0 ? (value < 1 ? value : 1) : 0;
        }

        constexpr ui1 PackNormalized(float value) noexcept
        {
            return static_cast<ui1>(value * 255.f + 0.5f);
        }

        constexpr ui1 PackHDR(float value) noexcept
        {
            return PackNormalized(ColorDetail::Saturate(value));
        }
    }

    struct Color24
    {
        ui1 r, g, b;
    };

    struct Color32
    {
        ui1 r, g, b, a;

        constexpr Color32(ui1 r, ui1 g, ui1 b, ui1 a) noexcept
            : r(r)
            , g(g)
            , b(b)
            , a(a)
        {
        }

        constexpr Color32(Color24 color, ui1 a) noexcept
            : r(color.r)
            , g(color.g)
            , b(color.b)
            , a(a)
        {
        }

        constexpr Color24 ToColor24() const noexcept
        {
            return { r, g, b };
        }
    };

    // NOTE: Clamp channels at construction and map NaN to zero.
    class Color01
    {
    private:
        float m_r, m_g, m_b, m_a;

    public:
        constexpr Color01(float r, float g, float b, float a) noexcept
            : m_r(ColorDetail::Saturate(r))
            , m_g(ColorDetail::Saturate(g))
            , m_b(ColorDetail::Saturate(b))
            , m_a(ColorDetail::Saturate(a))
        {
        }

        constexpr explicit Color01(Color32 c) noexcept
            : m_r(ColorDetail::Normalize(c.r))
            , m_g(ColorDetail::Normalize(c.g))
            , m_b(ColorDetail::Normalize(c.b))
            , m_a(ColorDetail::Normalize(c.a))
        {
        }

        constexpr Color01(Color24 c, float a) noexcept
            : m_r(ColorDetail::Normalize(c.r))
            , m_g(ColorDetail::Normalize(c.g))
            , m_b(ColorDetail::Normalize(c.b))
            , m_a(ColorDetail::Saturate(a))
        {
        }

        constexpr float R() const noexcept
        {
            return m_r;
        }

        constexpr float G() const noexcept
        {
            return m_g;
        }

        constexpr float B() const noexcept
        {
            return m_b;
        }

        constexpr float A() const noexcept
        {
            return m_a;
        }

        // clang-format off
        constexpr Color32 ToColor32() const noexcept
        {
            return
            {
                ColorDetail::PackNormalized(m_r),
                ColorDetail::PackNormalized(m_g),
                ColorDetail::PackNormalized(m_b),
                ColorDetail::PackNormalized(m_a)
            };
        }

        constexpr Color24 ToColor24() const noexcept
        {
            return
            {
                ColorDetail::PackNormalized(m_r),
                ColorDetail::PackNormalized(m_g),
                ColorDetail::PackNormalized(m_b)
            };
        }
        // clang-format on
    };

    struct ColorHDR
    {
        float r, g, b, a;

        constexpr ColorHDR(float r, float g, float b, float a) noexcept
            : r(r)
            , g(g)
            , b(b)
            , a(a)
        {
        }

        // clang-format off
        static constexpr ColorHDR From(Color24 c, float a) noexcept
        {
            return
            {
                ColorDetail::Normalize(c.r),
                ColorDetail::Normalize(c.g),
                ColorDetail::Normalize(c.b),
                a
            };
        }

        static constexpr ColorHDR From(Color32 c) noexcept
        {
            return
            {
                ColorDetail::Normalize(c.r),
                ColorDetail::Normalize(c.g),
                ColorDetail::Normalize(c.b),
                ColorDetail::Normalize(c.a)
            };
        }

        constexpr Color24 ToColor24() const noexcept
        {
            return
            {
                ColorDetail::PackHDR(r),
                ColorDetail::PackHDR(g),
                ColorDetail::PackHDR(b)
            };
        }

        constexpr Color32 ToColor32() const noexcept
        {
            return
            {
                ColorDetail::PackHDR(r),
                ColorDetail::PackHDR(g),
                ColorDetail::PackHDR(b),
                ColorDetail::PackHDR(a)
            };
        }
        // clang-format on

        static constexpr ColorHDR From(Color01 c) noexcept
        {
            return { c.R(), c.G(), c.B(), c.A() };
        }

        constexpr Color01 Saturated() const noexcept
        {
            return { r, g, b, a };
        }
    };

    static_assert(sizeof(Color24) == 3 && sizeof(Color32) == 4);
    static_assert(sizeof(Color01) == 16 && sizeof(ColorHDR) == 16);
}
