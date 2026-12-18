#pragma once
#include <string_view>

namespace FlintEngine::Runtime
{
    enum class Shape
    {
        None,
        Rectangle,
        Circle,
        Triangle,
        Top,
        Bottom
    };

    constexpr Shape ResolveShape(std::string_view type)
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
        if (type == "Android Top")
        {
            return Shape::Top;
        }
        if (type == "Android Bottom")
        {
            return Shape::Bottom;
        }
        return Shape::None;
    }
}
