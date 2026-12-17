#include "Presentation/Application.h"
#include "Presentation/GUI.h"
#include <algorithm>
#include <android/log.h>

using namespace FlintEngine;

si4 FlintEngine::RunApplication(Window& window)
{
    const UTF8String _name{ u8"FlintEngine" };
    __android_log_write(ANDROID_LOG_INFO, _name, "Application started");

    return window.Run([&window]()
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
                const ui4 _color = y < _buffer.height / 2 ? 0xff68351c : 0xffc9ae34;
                std::fill_n(_pixels + y * _buffer.stride, _buffer.width, _color);
            }
        }
        ANativeWindow_unlockAndPost(_surface);
    });
}
