#pragma once
#include "Domain/Std/Core.h"

#include <bit>
#include <concepts>
#include <cstddef>
#include <type_traits>

namespace FlintEngine
{
    template <class T>
    struct XYZWTraits;

    template <class T>
    concept FloatXYZW =
        FlintStd::is_standard_layout_v<T>
        && FlintStd::is_trivially_copyable_v<T>
        && sizeof(T) == sizeof(float) * 4
        && FlintStd::same_as<typename XYZWTraits<T>::XType, float>
        && FlintStd::same_as<typename XYZWTraits<T>::YType, float>
        && FlintStd::same_as<typename XYZWTraits<T>::ZType, float>
        && FlintStd::same_as<typename XYZWTraits<T>::WType, float>
        && XYZWTraits<T>::m_xOffset == 0
        && XYZWTraits<T>::m_yOffset == sizeof(float)
        && XYZWTraits<T>::m_zOffset == sizeof(float) * 2
        && XYZWTraits<T>::m_wOffset == sizeof(float) * 3;

    template <FloatXYZW To, FloatXYZW From>
    constexpr To XYZWCast(const From& value) noexcept
    {
        return FlintStd::bit_cast<To>(value);
    }
}
