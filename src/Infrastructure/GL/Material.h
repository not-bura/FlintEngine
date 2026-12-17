#pragma once
#include "Domain/Color/Color.h"

namespace FlintEngine
{
    struct TextureFootprint
    {
        ui4 m_levels = 0;
        ui8 m_bytes = 0;

        constexpr TextureFootprint(ui4 width, ui4 height, bool mipmaps) noexcept
        {
            while (width && height)
            {
                ++m_levels;
                m_bytes += ui8(width) * height * sizeof(Color32);
                if (!mipmaps || (width == 1 && height == 1))
                {
                    break;
                }
                width = width > 1 ? width / 2 : 1;
                height = height > 1 ? height / 2 : 1;
            }
        }
    };

    enum class TextureHandle : ui8
    {
        None = 0
    };

    enum class TextureFilter
    {
        Nearest,
        Linear
    };

    enum class ShadingModel : ui4
    {
        Unlit,
        Lit,
        PBR,
        Toon
    };

    enum class BlendMode : ui4
    {
        Opaque,
        Alpha
    };

    struct Material
    {
        TextureHandle m_texture = TextureHandle::None;
        TextureFilter m_filter = TextureFilter::Linear;
        Color01 m_tint{ 1.f, 1.f, 1.f, 1.f };

        ShadingModel m_shading = ShadingModel::Lit;
        float m_metallic = 0.f;
        float m_roughness = 0.5f;
        BlendMode m_blend = BlendMode::Opaque;

        constexpr bool IsValid() const noexcept
        {
            return m_blend <= BlendMode::Alpha && m_shading <= ShadingModel::Toon &&
                   (m_filter == TextureFilter::Nearest || m_filter == TextureFilter::Linear) && m_metallic >= 0.f &&
                   m_metallic <= 1.f && m_roughness >= 0.f && m_roughness <= 1.f;
        }
    };
}
