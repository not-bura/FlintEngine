#include "Scene2D.h"
#include "Infrastructure/GL/Renderer2D.h"

namespace FlintEngine::Runtime
{
    void Scene2D::Draw(Renderer2D& draw, si4 width, si4 height) const
    {
        const auto _view = View(width, height);
        for (const auto& instance : m_instances)
        {
            draw.SetTransform(_view * instance.model);
            switch (instance.shape)
            {
            case Shape::Triangle:
                draw.Triangle({ 0, -1 }, { -1, 1 }, { 1, 1 }, { 1, 0.45f, 0.25f, 1 });
                break;
            case Shape::Circle:
                draw.Circle({ 0, 0 }, 1, { 0.16f, 0.9f, 0.72f, 0.8f });
                break;
            case Shape::Top:
                draw.Rect({ -1, -1 }, 2, 2, { 28.f / 255, 53.f / 255, 104.f / 255, 1 });
                break;
            case Shape::Bottom:
                draw.Rect({ -1, -1 }, 2, 2, { 52.f / 255, 174.f / 255, 201.f / 255, 1 });
                break;
            case Shape::Rectangle:
                draw.Rect({ -1, -1 }, 2, 2, { 0.23f, 0.45f, 1, 1 });
                break;
            }
        }
        draw.ResetTransform();
    }
}
