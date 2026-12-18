#include "Player.h"
#include "Infrastructure/GL/RenderContext.h"
#include "Infrastructure/GL/Renderer2D.h"
#include "Runtime/Scene2D.h"
#include <stdexcept>

namespace FlintEngine
{
    int Play(Window& window, Runtime::SceneData scene, bool smoke)
    {
        const Runtime::Scene2D _scene(scene.objects);
        if (!_scene.Count())
        {
            throw std::runtime_error("This player requires a scene with 2D shapes.");
        }
        const auto _handle = window.NativeHandle();
        RenderContext _context(_handle);
        Renderer2D _batch;
        RECT _previous{};
        const auto _frame = [&]()
        {
            RECT _bounds{};
            GetClientRect(_handle, &_bounds);
            if (!EqualRect(&_previous, &_bounds))
            {
                _batch.Clear();
                _scene.Draw(_batch, _bounds.right, _bounds.bottom);
                _previous = _bounds;
            }
            return _context.Render({ 0.06f, 0.08f, 0.14f, 1 }, _batch);
        };
        if (smoke)
        {
            for (ui4 i = 0; i < 3; ++i)
            {
                if (_frame())
                {
                    return 0;
                }
            }
            return 1;
        }
        return window.Run(_frame);
    }
}
