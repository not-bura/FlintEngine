#include "Domain/Std/Errors.h"
#include "Domain/Std/Math.h"
#include "Domain/Std/Values.h"

#include "Infrastructure/Script/NativeAPI.h"
#include "Player.h"
#ifdef FLINT_SCRIPT
#ifdef FLINT_SCRIPT_AOT
extern "C" __declspec(dllimport) float FLINT_SCRIPT_EXPORT(BackgroundBlue)(float);
#else
#include "Application/Script/JIT.h"
#include <functional>
#include "Infrastructure/IO/TextFile.h"
#endif
#include <cmath>
#endif
#include "Infrastructure/GL/RenderContext.h"
#include "Infrastructure/GL/Renderer2D.h"
#include "Presentation/Scene/Scene2D.h"
#include <stdexcept>

namespace FlintEngine
{
    int Play(Window& window, Runtime::SceneData scene, bool smoke)
    {
        const Runtime::Scene2D _scene(scene.objects);
        if (!_scene.Count())
        {
            throw FlintStd::runtime_error("This player requires a scene with 2D shapes.");
        }
        const auto _handle = window.NativeHandle();
        RenderContext _context(_handle);
        Renderer2D _batch;
        RECT _previous{};
#ifdef FLINT_SCRIPT
        const auto _start = GetTickCount64();
#ifndef FLINT_SCRIPT_AOT
        const auto _path = IO::ExecutableDirectory().Join(UTF8Text("Game.fassembly"));
        const auto _load = [&]() -> FlintStd::function<sf4(sf4)>
        {
            const auto _assembly = Script::Assembly::Load(_path);
            const auto& _fn = _assembly.Find("BackgroundBlue");
#ifdef FLINT_SCRIPT_JIT
            try
            {
                return Script::JITFunction(_fn);
            }
            catch (const FlintStd::runtime_error& error)
            {
                OutputDebugStringA(error.what());
            }
#endif
            return [_fn](sf4 seconds) { return Script::Execute(_fn, seconds); };
        };
        auto _blue = _load();
        bool _held = false;
#endif
#endif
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
            sf4 _color = 0.14f;
#ifdef FLINT_SCRIPT
            const auto _seconds = (GetTickCount64() - _start) * 0.001f;
#ifdef FLINT_SCRIPT_AOT
            const auto _value = FLINT_SCRIPT_EXPORT(BackgroundBlue)(_seconds);
#else
            const bool _reload = GetForegroundWindow() == _handle && GetAsyncKeyState(VK_F5) < 0;
            if (_reload && !_held)
            {
                try
                {
                    _blue = _load();
                }
                catch (const FlintStd::exception& error)
                {
                    OutputDebugStringA(error.what());
                }
            }
            _held = _reload;
            const auto _value = _blue(_seconds);
#endif
            if (FlintStd::isfinite(_value))
            {
                _color = _value;
            }
#endif
            return _context.Render({ 0.06f, 0.08f, _color, 1 }, _batch);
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
