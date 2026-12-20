#include "Script/NativeApi.h"
#include "Presentation/Application.h"
#include "Presentation/GUI.h"
#include <algorithm>
#include <android/log.h>

using namespace FlintEngine;
extern "C" float FLINT_SCRIPT_EXPORT(Band)(float);
extern "C" float FLINT_SCRIPT_EXPORT(ColorRed)(float);
extern "C" float FLINT_SCRIPT_EXPORT(ColorGreen)(float);
extern "C" float FLINT_SCRIPT_EXPORT(ColorBlue)(float);

static ui4 Channel(sf4 value)
{
    return static_cast<ui4>(std::clamp(value, 0.f, 1.f) * 255.f + 0.5f);
}

si4 FlintEngine::RunApplication(Window& window)
{
    const UTF8String _name{ u8"FlintEngine" };
    __android_log_write(ANDROID_LOG_INFO, _name, "Application started");

    return window.Run(
        [&window]()
        {
            auto* _surface = window.NativeHandle();
            ANativeWindow_Buffer _buffer{};
            if (ANativeWindow_lock(_surface, &_buffer, nullptr) != 0)
            {
                return;
            }

            if (_buffer.format == WINDOW_FORMAT_RGBA_8888 || _buffer.format == WINDOW_FORMAT_RGBX_8888)
            {
                auto* _pixels = static_cast<ui4*>(_buffer.bits);
                for (si4 y = 0; y < _buffer.height; ++y)
                {
                    const auto _slot = FLINT_SCRIPT_EXPORT(Band)((float(y) + 0.5f) / _buffer.height);
                    const ui4 _color = Channel(FLINT_SCRIPT_EXPORT(ColorRed)(_slot)) |
                                       (Channel(FLINT_SCRIPT_EXPORT(ColorGreen)(_slot)) << 8) |
                                       (Channel(FLINT_SCRIPT_EXPORT(ColorBlue)(_slot)) << 16) | 0xff000000u;
                    std::fill_n(_pixels + y * _buffer.stride, _buffer.width, _color);
                }
            }
            ANativeWindow_unlockAndPost(_surface);
        });
}
