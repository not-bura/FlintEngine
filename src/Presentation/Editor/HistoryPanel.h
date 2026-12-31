#pragma once
#include "Domain/Std/Containers.h"

#include "ScrollBar.h"
#include "Application/Editor/SceneSession.h"
#include "Presentation/UI/UI.h"

namespace FlintEngine::Editor
{
    class HistoryPanel
    {
    private:
        si4 m_rowHeight = 24;
        UI::ElementHandle m_list;
        UI::Rect m_bounds{ 0, 0, 0, 0 };
        size m_first = 0;
        size m_rows = 0;
        size m_total = 0;
        size m_cursor = 0;

        bool Contains(si4 x, si4 y) const;

    public:
        void Bind(UI::ElementHandle list)
        {
            m_list = list;
        }
        void Arrange(UI::Tree& tree, const SceneSession& session);
        bool Scroll(si4 x, si4 y, si4 rows);
        bool Seek(si4 x, si4 y, SceneSession& session) const;
        void Emit(UI::DrawCommandBuffer& buffer, const UI::Tree& tree, const SceneSession& session, FlintEngine::List<ScrollBar>* bars = nullptr) const;
    };
}
