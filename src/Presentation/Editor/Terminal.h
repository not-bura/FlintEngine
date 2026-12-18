#pragma once
#include "Domain/Type.h"
#include "Domain/IO/Path.h"
#include <deque>
#include <memory>
#include <vector>

namespace FlintEngine::Editor
{
    class Terminal
    {
        struct Process;
        std::unique_ptr<Process> m_process;
        std::deque<std::string> m_lines{ "" };
        std::string m_sequence, m_pending;
        size m_column = 0, m_row = 0, m_top = 0;
        size m_height = 24;
        bool m_cursor = true, m_ascii = true;
        void Control(char code);
        void Feed(std::string_view bytes);
        void Move(size row);

    public:
        Terminal();
        ~Terminal();
        bool Start(size kind, const Path& directory);
        void Send(std::string_view bytes);
        bool Poll();
        void Resize(si4 columns, si4 rows);
        UTF8Text Line(size row, bool cursor = true) const;
        size Count() const;
        bool Running() const;
        size scroll = 0;
    };

    class Terminals
    {
        struct Session
        {
            std::shared_ptr<Terminal> terminal;
            size kind;
        };
        std::vector<Session> m_sessions;
        size m_current = 0, m_kind = 0;
        bool m_failed = false;

    public:
        std::shared_ptr<Terminal> Current() const;
        bool Action(std::string_view id, const Path& project);
        UTF8Text Label(std::string_view id) const;
        bool Poll();
    };
}
