#pragma once
#include "Domain/Std/Text.h"

#include <string_view>

namespace FlintEngine::Runtime
{
    enum class Shape
    {
        None,
        Rectangle,
        Circle,
        Triangle
    };

    constexpr Shape ResolveShape(FlintStd::string_view type)
    {
        if (type == "Rectangle")
        {
            return Shape::Rectangle;
        }
        if (type == "Circle")
        {
            return Shape::Circle;
        }
        if (type == "Triangle")
        {
            return Shape::Triangle;
        }
        return Shape::None;
    }
}
