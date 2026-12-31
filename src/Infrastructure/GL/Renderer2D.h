#pragma once
#include "Domain/Collections/Span.hpp"
#include "Domain/Std/Containers.h"

#include "Domain/Graphics/MaskVertex.h"
#include "Domain/Math/Matrix3x3.h"
#include "Domain/Type.h"
#include <vector>

namespace FlintEngine
{
    struct Vertex2D
    {
        Point2D position;
        Color01 color;
    };

    class Renderer2D
    {
    private:
        friend class RenderContext;
        FlintEngine::List<Vertex2D> m_vertices;
        FlintEngine::List<ui4> m_indices;

        Matrix3x3 m_transform;
        bool m_transformed = false;

        Point2D Position(Point2D point) const noexcept
        {
            return m_transformed ? m_transform.TransformPoint(point) : point;
        }

        void Quad(Point2D a, Point2D b, Point2D c, Point2D d, Color01 color);

    public:
        Span<const Vertex2D> Vertices() const noexcept
        {
            return m_vertices;
        }
        Span<const ui4> Indices() const noexcept
        {
            return m_indices;
        }
        void Clear() noexcept;
        void SetTransform(const Matrix3x3& transform);
        void ResetTransform() noexcept
        {
            m_transformed = false;
        }

        void Triangle(Point2D a, Point2D b, Point2D c, Color01 color);
        void Rect(Point2D origin, float width, float height, Color01 color);
        void Line(Point2D start, Point2D end, float width, Color01 color);
        void Circle(Point2D center, float radius, Color01 color, unsigned segments = 64);
    };
}
