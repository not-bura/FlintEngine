#include "Domain/Std/Values.h"

#include "Application.h"
#include "GUI.h"
#include <android_native_app_glue.h>

using namespace FlintEngine;

Window::Window(android_app& app)
    : m_app(app)
{
}

ANativeWindow* Window::NativeHandle() const noexcept
{
    return m_app.window;
}

AAssetManager* Window::Assets() const noexcept
{
    return m_app.activity->assetManager;
}

static bool Poll(android_app& app, si4 timeout)
{
    void* _data = nullptr;
    const auto _result = ALooper_pollOnce(timeout, nullptr, nullptr, &_data);
    if (_result >= 0 && _data)
    {
        const auto _source = static_cast<android_poll_source*>(_data);
        _source->process(&app, _source);
    }
    return _result != ALOOPER_POLL_ERROR;
}

si4 Window::Run(const FlintStd::function<void()>& onFrame)
{
    while (!m_app.destroyRequested)
    {
        const bool _active = m_app.window && m_app.activityState == APP_CMD_RESUME;
        if (!Poll(m_app, _active ? 0 : -1))
        {
            return 1;
        }

        // NOTE: Processing a command can invalidate the previous surface.
        if (!m_app.destroyRequested && m_app.window && m_app.activityState == APP_CMD_RESUME)
        {
            onFrame();
        }
    }
    return 0;
}

extern "C" void android_main(android_app* app)
{
    Window _window{ *app };
    app->userData = &_window;
    app->onAppCmd = [](android_app* source, int32_t command)
    {
        auto& _owner = *static_cast<Window*>(source->userData);
        if (command == APP_CMD_TERM_WINDOW && _owner.onSurfaceLost)
        {
            _owner.onSurfaceLost();
        }
    };
    RunApplication(_window);
    app->onAppCmd = nullptr;
    app->userData = nullptr;
    if (!app->destroyRequested)
    {
        ANativeActivity_finish(app->activity);
        while (!app->destroyRequested && Poll(*app, -1))
        {
        }
    }
}
