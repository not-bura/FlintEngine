#include "Shapes2D.h"
#include <numbers>
#include "Domain/Math/Point2DConversions.h"
#include "Infrastructure/GL/Renderer2D.h"

namespace FlintEngine::Samples
{
    void DrawScene(Renderer2D& draw)
    {
        draw.SetTransform(Matrix3x3::Translation(270, 265) * Matrix3x3::Scale(110, 110));
        draw.Rect({ -1, -1 }, 2, 2, { 0.23f, 0.45f, 1, 1 });
        draw.ResetTransform();
        draw.Triangle({ 480, 90 }, { 335, 375 }, { 625, 375 }, { 1, 0.45f, 0.25f, 1 });
        draw.Circle({ 640, 265 }, 115, { 0.16f, 0.9f, 0.72f, 0.8f });
    }

    void DrawProject(Renderer2D& draw, std::span<const SceneObject> objects, si4 width, si4 height)
    {
        constexpr float _rad = std::numbers::pi_v<float> / 180;
        const float _fit = (std::min)(width / 960.f, height / 540.f);
        auto _view = Matrix3x3::Translation(width * 0.5f, height * 0.5f) * Matrix3x3::Scale(_fit, _fit);
        for (const auto& object : objects)
        {
            if (object.component == "Camera")
            {
                const auto& _t = object.transform;
                _view = _view * Matrix3x3::Rotation(_t.rotation.Z * _rad) *
                        Matrix3x3::Translation(-50 * _t.position.X, 50 * _t.position.Y);
                break;
            }
        }
        for (const auto& object : objects)
        {
            const auto& _t = object.transform;
            const auto _kind = object.component.View();
            draw.SetTransform(_view * Matrix3x3::Translation(50 * _t.position.X, -50 * _t.position.Y) *
                              Matrix3x3::Rotation(-_t.rotation.Z * _rad) *
                              Matrix3x3::Scale(25 * _t.scale.X, 25 * _t.scale.Y));
            if (_kind == "Triangle")
            {
                draw.Triangle({ 0, -1 }, { -1, 1 }, { 1, 1 }, { 1, 0.45f, 0.25f, 1 });
            }
            else if (_kind == "Circle")
            {
                draw.Circle({ 0, 0 }, 1, { 0.16f, 0.9f, 0.72f, 0.8f });
            }
            else if (_kind == "Rectangle" || _kind == "Android Top" || _kind == "Android Bottom")
            {
                const Color01 _color = _kind == "Android Top"      ? Color01{ 28.f / 255, 53.f / 255, 104.f / 255, 1 }
                                       : _kind == "Android Bottom" ? Color01{ 52.f / 255, 174.f / 255, 201.f / 255, 1 }
                                                                   : Color01{ 0.23f, 0.45f, 1, 1 };
                draw.Rect({ -1, -1 }, 2, 2, _color);
            }
        }
        draw.ResetTransform();
    }

    void DrawCursor(HWND window, Renderer2D& draw)
    {
        POINT _cursor{};
        GetCursorPos(&_cursor);
        ScreenToClient(window, &_cursor);
        auto _mouse = XYCast<Point2D>(Vector2{ float(_cursor.x), float(_cursor.y) });

        RECT _area{};
        GetClientRect(window, &_area);
        draw.Line({ _area.right * 0.5f, _area.bottom * 0.5f }, _mouse, 3, { 1, 1, 1, 0.6f });
        draw.Circle(_mouse, 10, { 1, 1, 1, 1 });
    }
}
