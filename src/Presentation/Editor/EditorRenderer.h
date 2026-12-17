#pragma once
#include "Presentation/UI/UI.h"
#include <windows.h>

namespace FlintEngine::Editor
{
    class EditorRenderer
    {
        struct State;
        std::unique_ptr<State> m_state;

    public:
        explicit EditorRenderer(HWND window);
        ~EditorRenderer();
        bool Draw(HDC screen, const UI::DrawCommandBuffer& buffer);
    };
}
