#pragma once
#include "Presentation/UI/UI.h"
#include "Application/Editor/Shortcuts.h"

namespace FlintEngine::Editor
{
    enum class Action
    {
        None,
        Undo,
        Redo,
        ResetTransform,
        EditShortcuts,
        ShowPanel,
        ResetLayout,
        NewProject,
        OpenProject,
        SaveProject,
        SaveAs,
        CloseProject,
        Reload,
        Exit
    };

    struct Command
    {
        Action action = Action::None;
        UI::Index panel{};
    };

    class MenuBar
    {
        struct MenuItem
        {
            UI::Index index;
            UI::StringId title;
            Command command;
            Utf8Text id;
            UI::Rect bounds{};
            bool enabled = true;
        };
        struct Menu
        {
            UI::Index index;
            std::vector<MenuItem> items;
        };
        std::vector<Menu> m_menus;
        UI::Index m_open, m_hover;
        si4 m_itemHeight = ItemHeight;
        Menu* Current();

    public:
        struct Entry
        {
            Utf8Text id;
            Utf8Text title;
        };
        std::vector<Entry> Entries(const UI::Definition& source) const;
        Command Lookup(const Shortcuts& shortcuts, const Utf8Text& key) const;
        static constexpr si4 ItemHeight = 22;

        si4 HeaderHeight(const UI::Tree& tree) const
        {
            return m_menus.empty() ? 0 : tree.Bounds(m_menus.front().index).height;
        }

        MenuBar(const UI::Definition& source, UI::Tree& tree);
        void Arrange(UI::Tree& tree, UI::Rect bounds, bool undo, bool redo);
        bool Press(UI::Tree& tree, si4 x, si4 y, Command& command);
        bool Move(UI::Tree& tree, si4 x, si4 y);
        void Close(UI::Tree& tree);
        bool Open() const;
        bool HeaderAt(const UI::Tree& tree, si4 x, si4 y) const;
        void Navigate(UI::Tree& tree, si4 horizontal, si4 vertical);
        Command Accept(UI::Tree& tree);
        UI::Rect ActiveHeader(const UI::Tree& tree) const;
        UI::Rect PopupBounds();
        void PositionPopup(si4 x, si4 y);
        void EmitPopup(UI::DrawCommandBuffer& buffer, const UI::Tree& tree, const Shortcuts& shortcuts);
    };
}
