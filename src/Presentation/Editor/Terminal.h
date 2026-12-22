#pragma once
#include "Domain/Std/Containers.h"
#include "Domain/Std/Memory.h"
#include "Domain/Std/Text.h"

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
        FlintStd::unique_ptr<Process> m_process;
        FlintStd::deque<FlintStd::string> m_lines{ "" };
        FlintStd::string m_sequence, m_pending;
        size m_column = 0, m_row = 0, m_top = 0;
        size m_height = 24;
        bool m_cursor = true, m_ascii = true;
        void Control(char code);
        void Feed(FlintStd::string_view bytes);
        void Move(size row);

    public:
        Terminal();
        ~Terminal();
        bool Start(size kind, const Path& directory);
        void Send(FlintStd::string_view bytes);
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
            FlintStd::shared_ptr<Terminal> terminal;
            size kind;
        };
        FlintEngine::List<Session> m_sessions;
        size m_current = 0, m_kind = 0;
        bool m_failed = false;

    public:
        FlintStd::shared_ptr<Terminal> Current() const;
        bool Action(FlintStd::string_view id, const Path& project);
        UTF8Text Label(FlintStd::string_view id) const;
        bool Poll();
    };
}
