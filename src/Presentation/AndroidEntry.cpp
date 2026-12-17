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

si4 Window::Run(const std::function<void()>& onFrame)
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
    RunApplication(_window);
    if (!app->destroyRequested)
    {
        ANativeActivity_finish(app->activity);
        while (!app->destroyRequested && Poll(*app, -1))
        {
        }
    }
}
