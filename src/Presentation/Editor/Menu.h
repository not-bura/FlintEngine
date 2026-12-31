#pragma once
#include "Domain/Std/Containers.h"

#include "Commands.h"
#include "Presentation/UI/UI.h"
#include "Application/Editor/Shortcuts.h"

namespace FlintEngine::Editor
{
    struct Command
    {
        Action action = Action::None;
        UI::Index panel{ ~ui4(0) };
    };

    class TabMenu
    {
    private:
        si4 m_row = -1;
        si4 m_child = -1;
        si4 m_height = 22;
        FlintEngine::List<UTF8Text> m_names;
        FlintEngine::List<UTF8Text> m_list;
        static constexpr si4 LIST = -6;
        UI::Rect m_work{ 0, 0, 0, 0 };
        si4 m_offset = 0;
        void FocusRow(si4 row);
        const FlintEngine::List<UTF8Text>& Children() const;
        struct Row
        {
            UTF8Text label;
            si4 command;
        };
        FlintEngine::List<Row> m_rows;

    public:
        static constexpr si4 DISABLE_FOLD = -1;
        static constexpr si4 MOVE_FIRST = -2;
        static constexpr si4 MOVE_LEFT = -3;
        static constexpr si4 MOVE_RIGHT = -4;
        static constexpr si4 MOVE_LAST = -5;
        UI::Rect root{ 0, 0, 0, 0 }, submenu{ 0, 0, 0, 0 };
        void Open(const UI::Tree& tree, UI::Rect work, si4 x, si4 y, FlintEngine::List<UTF8Text> names, bool close,
                  bool fold = false, si4 position = -1, si4 count = 0, FlintEngine::List<UTF8Text> list = {});
        void OpenChild(const UI::Tree& tree, UI::Rect work, UI::Rect parent, FlintEngine::List<UTF8Text> names);
        void Scroll(si4 delta);
        bool Listing() const
        {
            return m_row >= 0 && m_rows[m_row].command == LIST;
        }
        bool Move(si4 x, si4 y);
        void Navigate(si4 horizontal, si4 vertical);
        si4 Choice() const;
        bool Expanded() const
        {
            return Listing() || (m_row >= 0 && m_rows[m_row].command == 0);
        }
        void Emit(UI::DrawCommandBuffer& buffer, const UI::Tree& tree, bool child) const;
    };

    class MenuBar
    {
    private:
        struct MenuItem
        {
            UI::Index index;
            UI::StringId title;
            Command command;
            UTF8Text id;
            UI::Rect bounds{ 0, 0, 0, 0 };
            bool enabled = true;
        };
        struct Menu
        {
            UI::Index index;
            FlintEngine::List<MenuItem> items;
        };
        FlintEngine::List<Menu> m_menus;
        FlintEngine::List<MenuItem> m_panelKeys;
        UI::Index m_open, m_hover;
        si4 m_itemHeight = ITEM_HEIGHT;
        Menu* Current();

    public:
        struct Entry
        {
            UTF8Text id;
            UTF8Text title;
        };
        FlintEngine::List<Entry> Entries(const UI::Definition& source) const;
        Command Lookup(const Shortcuts& shortcuts, const UTF8Text& key) const;
        static constexpr si4 ITEM_HEIGHT = 22;

        si4 HeaderHeight(const UI::Tree& tree) const
        {
            return m_menus.empty() ? 0 : tree.Bounds(m_menus.front().index).height;
        }

        MenuBar(const UI::Definition& source, UI::Tree& tree, const Commands& commands = LoadCommands());
        void Arrange(UI::Tree& tree, UI::Rect bounds, bool undo, bool redo);
        bool Press(UI::Tree& tree, si4 x, si4 y, Command& command);
        bool Move(UI::Tree& tree, si4 x, si4 y);
        void Close(UI::Tree& tree);
        bool Open() const;
        bool HeaderAt(const UI::Tree& tree, si4 x, si4 y) const;
        void Navigate(UI::Tree& tree, si4 horizontal, si4 vertical);
        Command Accept(UI::Tree& tree);
        UI::Rect ActiveHeader(const UI::Tree& tree) const;
        Action Branch(UI::Rect& bounds);
        UI::Rect PopupBounds();
        void PositionPopup(si4 x, si4 y);
        void EmitPopup(UI::DrawCommandBuffer& buffer, const UI::Tree& tree, const Shortcuts& shortcuts);
    };
}
