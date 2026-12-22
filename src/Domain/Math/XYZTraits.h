#pragma once
#include "Domain/Std/Core.h"

#include <bit>
#include <concepts>
#include <cstddef>
#include <type_traits>

namespace FlintEngine
{
    template <class T>
    struct XYZTraits;

    template <class T>
    concept FloatXYZ =
        FlintStd::is_standard_layout_v<T>
        && FlintStd::is_trivially_copyable_v<T>
        && sizeof(T) == sizeof(float) * 3
        && FlintStd::same_as<typename XYZTraits<T>::XType, float>
        && FlintStd::same_as<typename XYZTraits<T>::YType, float>
        && FlintStd::same_as<typename XYZTraits<T>::ZType, float>
        && XYZTraits<T>::m_xOffset == 0
        && XYZTraits<T>::m_yOffset == sizeof(float)
        && XYZTraits<T>::m_zOffset == sizeof(float) * 2;

    template <FloatXYZ To, FloatXYZ From>
    constexpr To XYZCast(const From& value) noexcept
    {
        return FlintStd::bit_cast<To>(value);
    }
}
