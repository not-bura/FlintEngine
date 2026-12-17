#pragma once
#include "Presentation/UI/UI.h"

namespace FlintEngine::Editor
{
    enum class Action
    {
        None,
        Undo,
        Redo,
        ResetTransform,
        ShowPanel,
        ResetLayout,
        Reload,
        Exit
    };

    struct Command
    {
        Action m_action = Action::None;
        UI::Index m_panel{};
    };

    class MenuBar
    {
        struct MenuItem
        {
            UI::Index m_index;
            UI::StringId m_title;
            Command m_command;
            UI::Rect m_bounds{};
            bool m_enabled = true;
        };
        struct Menu
        {
            UI::Index m_index;
            std::vector<MenuItem> m_items;
        };
        std::vector<Menu> m_menus;
        UI::Index m_open, m_hover;
        Menu* Current();

    public:
        MenuBar(const UI::Definition& source, UI::Tree& tree);
        void Arrange(UI::Tree& tree, UI::Rect bounds, bool undo, bool redo);
        bool Press(UI::Tree& tree, si4 x, si4 y, Command& command);
        void Move(UI::Tree& tree, si4 x, si4 y);
        void Close(UI::Tree& tree);
        bool Open() const;
        bool HeaderAt(const UI::Tree& tree, si4 x, si4 y) const;
        void Navigate(UI::Tree& tree, si4 horizontal, si4 vertical);
        Command Accept(UI::Tree& tree);
        void Emit(UI::DrawCommandBuffer& buffer) const;
    };
}
