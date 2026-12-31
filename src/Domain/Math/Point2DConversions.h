#pragma once
#include "Point2D.h"
#include "Vector2.h"
#include "XYTraits.h"

namespace FlintEngine
{
    template <> struct XYTraits<Point2D>
    {
        using XType = decltype(Point2D::x);
        using YType = decltype(Point2D::y);
        static constexpr auto X_OFFSET = offsetof(Point2D, x);
        static constexpr auto Y_OFFSET = offsetof(Point2D, y);
    };

    template <> struct XYTraits<Vector2>
    {
        using XType = decltype(Vector2::X);
        using YType = decltype(Vector2::Y);
        static constexpr auto X_OFFSET = offsetof(Vector2, X);
        static constexpr auto Y_OFFSET = offsetof(Vector2, Y);
    };

    static_assert(FloatXY<Point2D> && FloatXY<Vector2>);
}
