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
