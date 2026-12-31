#include "Domain/Std/Containers.h"
#include "Domain/Collections/Span.hpp"

#include "Presentation/Scene/Scene2D.h"
#include "Infrastructure/GL/Renderer2D.h"

namespace FlintEngine::Runtime
{
    void Scene2D::Draw(Renderer2D& draw, si4 width, si4 height, Span<const Color01> palette) const
    {
        const auto _view = View(width, height);
        for (const auto& instance : m_instances)
        {
            draw.SetTransform(_view * instance.model);
            const auto _slot = instance.slot;
            const auto _color = [&](Color01 fallback) { return _slot < palette.size() ? palette[_slot] : fallback; };
            switch (instance.shape)
            {
            case Shape::Triangle:
                draw.Triangle({ 0, -1 }, { -1, 1 }, { 1, 1 }, _color({ 1, 0.45f, 0.25f, 1 }));
                break;
            case Shape::Circle:
                draw.Circle({ 0, 0 }, 1, _color({ 0.16f, 0.9f, 0.72f, 0.8f }));
                break;
            case Shape::Rectangle:
                draw.Rect({ -1, -1 }, 2, 2, _color({ 0.23f, 0.45f, 1, 1 }));
                break;
            }
        }
        draw.ResetTransform();
    }
}
