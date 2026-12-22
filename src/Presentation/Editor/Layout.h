#pragma once
#include "Domain/Std/Containers.h"
#include "Domain/Std/Memory.h"
#include "Domain/Std/Text.h"
#include "Domain/Std/Values.h"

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
            UTF8Char name;
            sf4 step;
        };
        SceneSession* m_session;
        SceneSession& Session() const
        {
            return *m_session;
        }
        FlintStd::shared_ptr<const UI::Definition> m_source;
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
        FlintStd::map<ui4, FlintStd::unique_ptr<Workspace>> m_copies;
        void EmitContent(UI::DrawCommandBuffer& buffer, ShortcutPanel* shortcuts);
        FlintEngine::List<Field> m_fields;
        UI::ElementHandle m_undo, m_redo, m_reset;
        UI::ElementHandle m_editing;
        UTF8Text m_input, m_draft;
        UI::ElementHandle m_command;
        FlintStd::deque<UTF8Text> m_commands;
        size m_recall = 0;
        bool m_replace = false;
        UI::ElementHandle m_selection, m_component;
        UI::ElementHandle m_customRow, m_customValue, m_nextProperty;
        const CustomProperty* m_property = nullptr;
        size m_propertyIndex = 0;
        void RefreshProperties();
        void RunEdit(FlintStd::string_view line);

    public:
        FlintStd::function<void(PlaybackCommand)> onPlayback;
        UI::ElementHandle playbackHover, playbackPressed;
        UI::ElementHandle PlaybackAt(si4 x, si4 y);
        void StopPlayback();
        void UseSession(SceneSession& scene);
        void SetProject(const Path& path, bool dirty);
        void Refresh();
        FlintStd::shared_ptr<const Commands> catalog;
        FlintStd::shared_ptr<Panels> panels;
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
        FlintEngine::List<ScrollBar> scrollBars;
        explicit Workspace(FlintStd::shared_ptr<const UI::Definition> source, SceneSession& session,
                           FlintStd::shared_ptr<Panels> shared = {}, FlintStd::shared_ptr<const Commands> commands = {});
        void Activate(UI::ElementHandle handle, bool decrease = false);
        void Emit(UI::DrawCommandBuffer& buffer, ShortcutPanel* shortcuts = nullptr);
        void Undo();
        void Redo();
    };
}
