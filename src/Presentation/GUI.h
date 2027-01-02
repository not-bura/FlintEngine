#pragma once

#include "Domain/Std/Values.h"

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
        Window& operator = (const Window&) = delete;

        si4 Run(const FlintStd::function<void()>& onFrame);

#if defined(_WIN32)
        Window(Window&& other) noexcept;
        ~Window();

        static FlintStd::optional<Window> TryCreate(HINSTANCE instance, int showCommand, UTF8StringView title,
                                               si4 width, si4 height);
        si4 Run(const FlintStd::function<bool(const MSG&)>& onMessage, const FlintStd::function<void()>& onFrame);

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
        FlintStd::function<void()> onSurfaceLost;

    private:
        android_app& m_app;
#endif
    };
}
