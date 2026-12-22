#pragma once
#include "Domain/Std/Core.h"
#include "Domain/Std/Memory.h"

#include "Win32Renderer.h"

namespace FlintEngine::Editor
{
    class ViewCanvas
    {
    private:
        FlintStd::shared_ptr<const UI::Definition> m_source;
        UI::Tree m_tree;
        UI::DrawCommandBuffer m_buffer;
        FlintStd::unique_ptr<EditorRenderer> m_renderer;

    public:
        explicit ViewCanvas(FlintStd::shared_ptr<const UI::Definition> source)
            : m_source(FlintStd::move(source))
            , m_tree(m_source)
        {
        }

        bool Draw(HWND window, si4 width, si4 height)
        {
            if (!m_renderer)
            {
                m_renderer = CreateWindowRenderer(window);
            }
            m_tree.Arrange({ 0, 0, width, height });
            m_tree.Emit(m_buffer);
            return m_renderer->Draw(m_buffer);
        }

        bool Toggle(si4 x, si4 y)
        {
            const auto _hit = m_tree.HitTest(x, y);
            auto* _state = m_tree.Resolve(_hit);
            if (!_state || !_state->style.enabled || m_source->Get(m_source->elements.at(_hit.index.value).type) != "button")
            {
                return false;
            }
            _state->selected = !_state->selected;
            return true;
        }
    };
}
