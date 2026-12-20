#pragma once

#include "Domain/UTF8/UTF8.h"
#include <functional>

#if defined(_WIN32)
#include <Windows.h>
#include <optional>
#elif defined(__ANDROID__)
#include <android/native_window.h>
#include <android/asset_manager.h>
struct android_app;
#endif

namespace FlintEngine
{
    class Window
    {
    public:
        Window(const Window&) = delete;
        Window& operator=(const Window&) = delete;

        si4 Run(const std::function<void()>& onFrame);

#if defined(_WIN32)
        Window(Window&& other) noexcept;
        ~Window();

        static std::optional<Window> TryCreate(HINSTANCE instance, int showCommand, UTF8String title,
                                               si4 width, si4 height);
        si4 Run(const std::function<bool(const MSG&)>& onMessage, const std::function<void()>& onFrame);

        HWND NativeHandle() const noexcept
        {
            return m_handle;
        }

    private:
        explicit Window(HWND handle);
        HWND m_handle;
#elif defined(__ANDROID__)
        explicit Window(android_app& app);
        ANativeWindow* NativeHandle() const noexcept;
        AAssetManager* Assets() const noexcept;
        std::function<void()> onSurfaceLost;

    private:
        android_app& m_app;
#endif
    };
}
