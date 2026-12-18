#pragma once
#include "ScrollBar.h"
#include "Terminal.h"
#include "Application/Editor/SceneSession.h"
#include "Infrastructure/IO/Directory.h"
#include "Presentation/UI/UI.h"
#include <deque>
#include <set>

namespace FlintEngine::Editor
{
    // A secondary view keeps its own browsing, expansion and scroll state.
    class Panels
    {
    private:
        struct Message
        {
            UTF8Text text;
            bool error;
        };
        std::shared_ptr<Terminals> m_shells = std::make_shared<Terminals>();
        Path m_project, m_folder;
        std::vector<IO::Entry> m_files;
        std::optional<size> m_file;
        std::shared_ptr<Panels> m_primary;
        std::deque<Message> m_messages;
        const std::deque<Message>& LogEntries() const
        {
            return m_primary ? m_primary->LogEntries() : m_messages;
        }
        bool m_errors = false, m_collapse = false;
        size m_assets = 0, m_log = 0, m_objects = 0;
        size m_cursor = 0;
        std::optional<size> m_selected;
        std::set<UTF8Text> m_collapsed;
        std::vector<size> Visible(const SceneSession& session) const;
        void Browse(const Path& folder);
        size Messages() const;
        size Repeats(size index) const;

    public:
        Terminals& Shells() const
        {
            return m_primary ? m_primary->Shells() : *m_shells;
        }
        Panels() = default;
        explicit Panels(std::shared_ptr<Panels> primary)
            : m_primary(std::move(primary))
        {
        }
        void ShowAll()
        {
            m_errors = false;
            m_log = 0;
        }
        void Log(UTF8Text message, bool error = false);
        void SetProject(const Path& project, const SceneSession& session);
        void Refresh(const SceneSession& session);
        bool Action(std::string_view id, SceneSession& session);
        UTF8Text Label(std::string_view id, bool dirty) const;
        bool Press(const UI::Tree& tree, si4 x, si4 y, SceneSession& session);
        bool Scroll(const UI::Tree& tree, si4 x, si4 y, si4 delta, const SceneSession& session);
        void Emit(UI::DrawCommandBuffer& buffer, const UI::Tree& tree, const SceneSession& session, std::vector<ScrollBar>* bars = nullptr);
    };
}
