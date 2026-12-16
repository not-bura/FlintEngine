#pragma once
#include "Domain/Color/Color.h"
#include "Domain/Math/Point2D.h"
#include "Domain/Type.h"
#include <vector>

namespace FlintEngine
{
    struct Vertex2D
    {
        Point2D m_position;
        Color01 m_color;
    };

    class Renderer2D
    {
        friend class RenderContext;
        std::vector<Vertex2D> m_vertices;
        std::vector<ui4> m_indices;

        void Quad(Point2D a, Point2D b, Point2D c, Point2D d, Color01 color);

    public:
        void Clear() noexcept;
        void Triangle(Point2D a, Point2D b, Point2D c, Color01 color);
        void Rect(Point2D origin, float width, float height, Color01 color);
        void Line(Point2D start, Point2D end, float width, Color01 color);
        void Circle(Point2D center, float radius, Color01 color, unsigned segments = 64);
    };
}
