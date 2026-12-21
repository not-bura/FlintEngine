#pragma once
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
        std::unique_ptr<Impl> m_impl;

    public:
        explicit EditorHost(void (*onClosed)() = nullptr);
        ~EditorHost();
        void SetPlaybackHandler(std::function<void(PlaybackCommand)> handler);
        bool InitializeProjects(const wchar_t* path = nullptr);
        HWND CreateWindowHandle(HINSTANCE instance);
    };
}
