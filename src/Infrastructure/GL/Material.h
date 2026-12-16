#pragma once
#include "Domain/Color/Color.h"

namespace FlintEngine
{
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
        PBR
    };

    struct Material
    {
        TextureHandle m_texture = TextureHandle::None;
        TextureFilter m_filter = TextureFilter::Linear;
        Color01 m_tint{ 1.f, 1.f, 1.f, 1.f };

        ShadingModel m_shading = ShadingModel::Lit;
        float m_metallic = 0.f;
        float m_roughness = 0.5f;

        constexpr bool IsValid() const noexcept
        {
            return m_shading <= ShadingModel::PBR &&
                   (m_filter == TextureFilter::Nearest || m_filter == TextureFilter::Linear) && m_metallic >= 0.f &&
                   m_metallic <= 1.f && m_roughness >= 0.f && m_roughness <= 1.f;
        }
    };
}
