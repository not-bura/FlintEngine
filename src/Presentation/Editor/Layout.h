#pragma once
#include "Docking.h"
#include "HistoryPanel.h"
#include "Domain/IO/Path.h"
#include "Menu.h"
#include "Panels.h"
#include "PlaybackCommand.h"
#include "Application/Editor/SceneSession.h"
#include <array>
#include <functional>
#include "Presentation/UI/UI.h"
#include <string_view>

namespace FlintEngine::Editor
{
    class ShortcutPanel;

    class Workspace
    {
    private:
        struct Field
        {
            UI::ElementHandle button;
            Vector3 Transform::* group;
            sf4 Vector3::* axis;
            char name;
            sf4 step;
        };
        SceneSession* m_session;
        SceneSession& Session() const
        {
            return *m_session;
        }
        std::shared_ptr<const UI::Definition> m_source;
        UI::ElementHandle m_createScene;
        enum class PlaybackState
        {
            Stopped,
            Playing,
            Paused
        };
        PlaybackState m_playback = PlaybackState::Stopped;
        UI::ElementHandle m_play, m_pause, m_step;
        void RefreshPlayback();
        void Playback(PlaybackCommand command);
        void EmitPlayback(UI::DrawCommandBuffer& buffer);
        bool m_dirty = false;
        std::map<ui4, std::unique_ptr<Workspace>> m_copies;
        void EmitContent(UI::DrawCommandBuffer& buffer, ShortcutPanel* shortcuts);
        std::vector<Field> m_fields;
        UI::ElementHandle m_undo, m_redo, m_reset;
        UI::ElementHandle m_editing;
        UTF8Text m_input, m_draft;
        UI::ElementHandle m_command;
        std::deque<UTF8Text> m_commands;
        size m_recall = 0;
        bool m_replace = false;
        UI::ElementHandle m_selection, m_component;
        UI::ElementHandle m_customRow, m_customValue, m_nextProperty;
        const CustomProperty* m_property = nullptr;
        size m_propertyIndex = 0;
        void RefreshProperties();
        void RunEdit(std::string_view line);

    public:
        std::function<void(PlaybackCommand)> onPlayback;
        UI::ElementHandle playbackHover, playbackPressed;
        UI::ElementHandle PlaybackAt(si4 x, si4 y);
        void StopPlayback();
        void UseSession(SceneSession& scene);
        void SetProject(const Path& path, bool dirty);
        void Refresh();
        std::shared_ptr<const Commands> catalog;
        std::shared_ptr<Panels> panels;
        UI::Tree tree;
        bool Editing() const
        {
            return m_editing != UI::ElementHandle{};
        }
        bool BeginEdit(UI::ElementHandle handle);
        void Input(const UTF8Text& text);
        void Backspace();
        void EndEdit(bool commit);
        void SubmitCommand();
        void RecallCommand(bool older);
        Docking docking;
        MenuBar menu;
        void Arrange(UI::Rect bounds);
        Workspace& ContentAt(si4 x, si4 y);
        Workspace& EditView();
        bool Showing(UI::Index type) const;
        void Execute(Command command);
        UI::Rect ViewportBounds(UI::Index panel, bool game) const;
        HistoryPanel history;
        std::vector<ScrollBar> scrollBars;
        explicit Workspace(std::shared_ptr<const UI::Definition> source, SceneSession& session,
                           std::shared_ptr<Panels> shared = {}, std::shared_ptr<const Commands> commands = {});
        void Activate(UI::ElementHandle handle, bool decrease = false);
        void Emit(UI::DrawCommandBuffer& buffer, ShortcutPanel* shortcuts = nullptr);
        void Undo();
        void Redo();
    };
}
