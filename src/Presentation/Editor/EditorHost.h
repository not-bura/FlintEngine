#pragma once
#include "Domain/Std/Memory.h"
#include "Domain/Std/Values.h"

#include "PlaybackCommand.h"
#include <functional>
#include <memory>
#include <windows.h>

namespace FlintEngine::Editor
{
    class EditorHost
    {
    private:
        struct Impl;
        FlintStd::unique_ptr<Impl> m_impl;

    public:
        explicit EditorHost(void (*onClosed)() = nullptr);
        ~EditorHost();
        void SetPlaybackHandler(FlintStd::function<void(PlaybackCommand)> handler);
        bool InitializeProjects(const wchar_t* path = nullptr);
        HWND CreateWindowHandle(HINSTANCE instance);
    };
}
