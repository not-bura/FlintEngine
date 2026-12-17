#pragma once
#include "Application/Editor/SceneSession.h"
#include "Infrastructure/IO/Directory.h"
#include "Presentation/UI/UI.h"
#include <deque>
#include <set>

namespace FlintEngine::Editor
{
    // Shared by every dock host, including detached windows.
    class Panels
    {
        struct Message
        {
            Utf8Text text;
            bool error;
        };
        Path m_project, m_folder;
        std::vector<IO::Entry> m_files;
        std::optional<size> m_file;
        std::deque<Message> m_messages;
        bool m_errors = false;
        size m_assets = 0, m_log = 0, m_objects = 0;
        size m_cursor = 0;
        std::optional<size> m_selected;
        std::set<Utf8Text> m_collapsed;
        std::vector<size> Visible(const SceneSession& session) const;
        void Browse(const Path& folder);
        size Messages() const;

    public:
        void Log(Utf8Text message, bool error = false);
        void SetProject(const Path& project, const SceneSession& session);
        void Refresh(const SceneSession& session);
        bool Action(std::string_view id, SceneSession& session);
        Utf8Text Label(std::string_view id, bool dirty) const;
        bool Press(const UI::Tree& tree, si4 x, si4 y, SceneSession& session);
        bool Scroll(const UI::Tree& tree, si4 x, si4 y, si4 delta, const SceneSession& session);
        void Emit(UI::DrawCommandBuffer& buffer, const UI::Tree& tree, const SceneSession& session);
    };
}
