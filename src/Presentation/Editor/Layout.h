#pragma once
#include "Docking.h"
#include "HistoryPanel.h"
#include "Domain/IO/Path.h"
#include "Menu.h"
#include "Panels.h"
#include "Application/Editor/SceneSession.h"
#include <array>
#include "Presentation/UI/UI.h"
#include <string_view>

namespace FlintEngine::Editor
{
    std::shared_ptr<const UI::Definition> Parse(std::string_view source);

    class ShortcutPanel;

    class Workspace
    {
        struct Field
        {
            UI::ElementHandle button;
            Vector3 Transform::* group;
            sf4 Vector3::* axis;
            char name;
            sf4 step;
        };
        SceneSession& m_session;
        std::shared_ptr<const UI::Definition> m_source;
        UI::ElementHandle m_createScene;
        Path m_projectPath;
        bool m_dirty = false;
        std::vector<Field> m_fields;
        UI::ElementHandle m_undo, m_redo, m_reset;
        UI::ElementHandle m_editing;
        Utf8Text m_input;
        bool m_replace = false;
        UI::ElementHandle m_selection, m_component;

    public:
        void SetProject(const Path& path, bool dirty);
        void Refresh();
        std::shared_ptr<Panels> panels;
        UI::Tree tree;
        bool Editing() const
        {
            return m_editing != UI::ElementHandle{};
        }
        bool BeginEdit(UI::ElementHandle handle);
        void Input(const Utf8Text& text);
        void Backspace();
        void EndEdit(bool commit);
        Docking docking;
        MenuBar menu;
        void Arrange(UI::Rect bounds);
        void Execute(Command command);
        UI::ElementHandle grid;
        HistoryPanel history;
        explicit Workspace(std::shared_ptr<const UI::Definition> source, SceneSession& session,
                           std::shared_ptr<Panels> shared = {});
        void Activate(UI::ElementHandle handle, bool decrease = false);
        void Emit(UI::DrawCommandBuffer& buffer, ShortcutPanel* shortcuts = nullptr);
        void Undo();
        void Redo();
    };
}
