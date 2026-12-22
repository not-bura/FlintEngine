#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Math.h"

#include "Renderer2D.h"
#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace FlintEngine
{
    void Renderer2D::Clear() noexcept
    {
        m_vertices.clear();
        m_indices.clear();
        ResetTransform();
    }

    void Renderer2D::SetTransform(const Matrix3x3& transform)
    {
        if (!transform.IsAffine() ||
            !FlintStd::ranges::all_of(transform.values, [](float value) { return FlintStd::isfinite(value); }))
        {
            throw FlintStd::invalid_argument("Expected an affine 2D transform");
        }
        m_transform = transform;
        m_transformed = true;
    }

    void Renderer2D::Triangle(Point2D a, Point2D b, Point2D c, Color01 color)
    {
        auto _i = static_cast<ui4>(m_vertices.size());
        m_vertices.insert(m_vertices.end(), { { Position(a), color }, { Position(b), color }, { Position(c), color } });
        m_indices.insert(m_indices.end(), { _i, _i + 1, _i + 2 });
    }

    void Renderer2D::Quad(Point2D a, Point2D b, Point2D c, Point2D d, Color01 color)
    {
        auto _i = static_cast<ui4>(m_vertices.size());
        m_vertices.insert(
            m_vertices.end(),
            { { Position(a), color }, { Position(b), color }, { Position(c), color }, { Position(d), color } });
        m_indices.insert(m_indices.end(), { _i, _i + 1, _i + 2, _i, _i + 2, _i + 3 });
    }

    void Renderer2D::Rect(Point2D p, float width, float height, Color01 color)
    {
        Point2D _q{ p.x + width, p.y + height };

        Quad(p, { _q.x, p.y }, _q, { p.x, _q.y }, color);
    }

    void Renderer2D::Line(Point2D a, Point2D b, float width, Color01 color)
    {
        float _dx = b.x - a.x, _dy = b.y - a.y;

        float _length = FlintStd::hypot(_dx, _dy);
        if (!_length || width <= 0)
        {
            return;
        }

        // NOTE: Offset both sides by half the stroke width along the normal.
        float _x = -_dy * width / (2 * _length), _y = _dx * width / (2 * _length);

        Quad({ a.x + _x, a.y + _y }, { a.x - _x, a.y - _y }, { b.x - _x, b.y - _y },
             { b.x + _x, b.y + _y }, color);
    }

    void Renderer2D::Circle(Point2D center, float radius, Color01 color, unsigned segments)
    {
        if (segments < 3 || radius <= 0)
        {
            return;
        }

        auto _base = static_cast<ui4>(m_vertices.size());
        m_vertices.push_back({ Position(center), color });

        for (unsigned i = 0; i < segments; ++i)
        {
            float _angle = 2 * FlintStd::numbers::pi_v<float> * i / segments;
            const Point2D _point{ center.x + radius * FlintStd::cos(_angle), center.y + radius * FlintStd::sin(_angle) };
            m_vertices.push_back({ Position(_point), color });

            // NOTE: Close the fan by reusing the first rim vertex.
            auto _next = i + 1 == segments ? 0 : i + 1;
            m_indices.insert(m_indices.end(), { _base, _base + 1 + i, _base + 1 + _next });
        }
    }
}
