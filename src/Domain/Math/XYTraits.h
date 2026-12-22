#pragma once
#include "Domain/Std/Core.h"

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
        FlintStd::is_standard_layout_v<T>
        && FlintStd::is_trivially_copyable_v<T>
        && sizeof(T) == sizeof(float) * 2
        && FlintStd::same_as<typename XYTraits<T>::XType, float>
        && FlintStd::same_as<typename XYTraits<T>::YType, float>
        && XYTraits<T>::m_xOffset == 0
        && XYTraits<T>::m_yOffset == sizeof(float);

    template <FloatXY To, FloatXY From>
    constexpr To XYCast(const From& value) noexcept
    {
        return FlintStd::bit_cast<To>(value);
    }
}
