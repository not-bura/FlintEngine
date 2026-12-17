#pragma once
#include <bit>
#include <concepts>
#include <cstddef>
#include <type_traits>

namespace FlintEngine
{
    template <class T>
    struct XYTraits;

    template <class T>
    concept FloatXY =
        std::is_standard_layout_v<T>
        && std::is_trivially_copyable_v<T>
        && sizeof(T) == sizeof(float) * 2
        && std::same_as<typename XYTraits<T>::XType, float>
        && std::same_as<typename XYTraits<T>::YType, float>
        && XYTraits<T>::m_xOffset == 0
        && XYTraits<T>::m_yOffset == sizeof(float);

    template <FloatXY To, FloatXY From>
    constexpr To XYCast(const From& value) noexcept
    {
        return std::bit_cast<To>(value);
    }
}
