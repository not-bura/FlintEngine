#pragma once
#include <memory>
#include <windows.h>

namespace FlintEngine::Editor
{
    class EditorHost
    {
        struct Impl;
        std::unique_ptr<Impl> m_impl;

    public:
        explicit EditorHost(void (*onClosed)() = nullptr);
        ~EditorHost();
        bool InitializeProjects();
        HWND CreateWindowHandle(HINSTANCE instance);
    };
}
