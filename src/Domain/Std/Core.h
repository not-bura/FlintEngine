#pragma once

#include <bit>
#include <concepts>
#include <cstddef>
#include <initializer_list>
#include <limits>
#include <type_traits>
#include <utility>

namespace FlintStd
{
    using std::bit_cast;
    using std::bit_ceil;
    using std::convertible_to;
    using std::countr_zero;
    using std::exchange;
    using std::forward;
    using std::initializer_list;
    using std::is_constant_evaluated;
    using std::is_constructible_v;
    using std::is_convertible_v;
    using std::is_default_constructible_v;
    using std::is_integral_v;
    using std::is_standard_layout_v;
    using std::is_trivially_copyable_v;
    using std::make_pair;
    using std::move;
    using std::numeric_limits;
    using std::pair;
    using std::same_as;
    using std::swap;
}
