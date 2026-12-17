#pragma once
#include "Domain/Color/Color.h"

namespace FlintEngine
{
    struct TextureFootprint
    {
        ui4 levels = 0;
        ui8 bytes = 0;

        constexpr TextureFootprint(ui4 width, ui4 height, bool mipmaps) noexcept
        {
            while (width && height)
            {
                ++levels;
                bytes += ui8(width) * height * sizeof(Color32);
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
        TextureHandle texture = TextureHandle::None;
        TextureFilter filter = TextureFilter::Linear;
        Color01 tint{ 1.f, 1.f, 1.f, 1.f };

        ShadingModel shading = ShadingModel::Lit;
        float metallic = 0.f;
        float roughness = 0.5f;
        BlendMode blend = BlendMode::Opaque;

        constexpr bool IsValid() const noexcept
        {
            return blend <= BlendMode::Alpha && shading <= ShadingModel::Toon &&
                   (filter == TextureFilter::Nearest || filter == TextureFilter::Linear) && metallic >= 0.f &&
                   metallic <= 1.f && roughness >= 0.f && roughness <= 1.f;
        }
    };
}
