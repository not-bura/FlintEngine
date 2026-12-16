#pragma once
#include "Point2D.h"
#include "Vector2.h"
#include "XYTraits.h"

namespace FlintEngine
{
    template <> struct XYTraits<Point2D>
    {
        using XType = decltype(Point2D::m_x);
        using YType = decltype(Point2D::m_y);
        static constexpr auto m_xOffset = offsetof(Point2D, m_x);
        static constexpr auto m_yOffset = offsetof(Point2D, m_y);
    };

    template <> struct XYTraits<Vector2>
    {
        using XType = decltype(Vector2::X);
        using YType = decltype(Vector2::Y);
        static constexpr auto m_xOffset = offsetof(Vector2, X);
        static constexpr auto m_yOffset = offsetof(Vector2, Y);
    };

    static_assert(FloatXY<Point2D> && FloatXY<Vector2>);
}
