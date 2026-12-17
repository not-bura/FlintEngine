#pragma once
#include "Docking.h"
#include "Menu.h"
#include "Application/Editor/SceneSession.h"
#include <array>
#include "Presentation/UI/UI.h"
#include <string_view>

namespace FlintEngine::Editor
{
    std::shared_ptr<const UI::Definition> Parse(std::string_view source);

    class Workspace
    {
        struct Object
        {
            UI::ElementHandle m_button;
            size m_index;
        };
        struct Field
        {
            UI::ElementHandle m_button;
            Vector3 Transform::* m_group;
            sf4 Vector3::* m_axis;
            char m_name;
            sf4 m_step;
        };
        SceneSession& m_session;
        std::vector<Field> m_fields;
        UI::ElementHandle m_undo, m_redo, m_reset;
        std::vector<Object> m_objects;
        UI::ElementHandle m_selection, m_component;

    public:
        void Refresh();
        UI::Tree m_tree;
        Docking m_docking;
        MenuBar m_menu;
        void Arrange(UI::Rect bounds);
        void Execute(Command command);
        UI::ElementHandle m_reload, m_grid;
        explicit Workspace(std::shared_ptr<const UI::Definition> source, SceneSession& session);
        void Activate(UI::ElementHandle handle, bool decrease = false);
        void Emit(UI::DrawCommandBuffer& buffer);
        void Undo();
        void Redo();
    };
}
