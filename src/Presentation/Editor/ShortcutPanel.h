#pragma once
#include "Domain/Std/Containers.h"
#include "Domain/Std/Values.h"

#include "ScrollBar.h"
#include "Menu.h"

namespace FlintEngine::Editor
{
    class ShortcutPanel
    {
    private:
        using Layer = Shortcuts::Layer;
        struct Cell
        {
            size entry;
            Layer layer;
            size index;
        };
        struct Row
        {
            size entry, index;
        };
        Shortcuts& m_keys;
        UI::Index m_panel;
        FlintEngine::List<MenuBar::Entry> m_entries;
        FlintEngine::List<Row> m_rows;
        FlintStd::optional<Cell> m_recording;
        Layer m_column = Layer::Personal;
        UTF8Text m_status;
        si4 m_first = 0;
        void Rebuild();
        void Click(const UI::Tree& tree, UI::Rect bounds, si4 x, si4 y, bool right);

    public:
        explicit ShortcutPanel(Shortcuts& keys);
        void Refresh(const MenuBar& menu, const UI::Definition& source);
        UI::Index Panel() const
        {
            return m_panel;
        }
        UI::Rect Bounds(const UI::Tree& tree) const;
        bool Recording() const
        {
            return m_recording.has_value();
        }
        void Cancel();
        bool Press(const UI::Tree& tree, si4 x, si4 y, bool right);
        bool Scroll(const UI::Tree& tree, si4 x, si4 y, si4 delta);
        void Record(const UTF8Text& key, bool remove, bool unbind);
        void Emit(UI::DrawCommandBuffer& buffer, const UI::Tree& tree, FlintEngine::List<ScrollBar>* bars = nullptr);
    };
}
