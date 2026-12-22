#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Format.h"
#include "Domain/Std/Memory.h"
#include "Domain/Std/Text.h"
#include "Domain/Std/Thread.h"

#include "Terminal.h"
#include <algorithm>
#include <array>
#include <charconv>
#include <format>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <condition_variable>
#include <mutex>
#include <thread>
#endif

namespace FlintEngine::Editor
{
    namespace
    {
        constexpr FlintEngine::Array names{ "PowerShell", "cmd", "WSL", "Git Bash" };
    }

    struct Terminal::Process
    {
#ifdef _WIN32
        struct Handle
        {
            HANDLE value = nullptr;
            ~Handle()
            {
                if (value)
                {
                    CloseHandle(value);
                }
            }
        };
        Handle input, output, child, job;
        HPCON console = nullptr;
        FlintStd::mutex mutex;
        FlintStd::condition_variable_any ready;
        FlintStd::string received, queued;
        FlintStd::jthread reader, writer;
        COORD dimensions{ 100, 24 };

        ~Process()
        {
            writer.request_stop();
            if (job.value)
            {
                TerminateJobObject(job.value, 1);
            }
            // NOTE: Keep draining the output pipe until ConPTY has flushed its final frame.
            if (console)
            {
                ClosePseudoConsole(console);
            }
        }

        bool Launch(size kind, const Path& directory)
        {
            wchar_t _system[MAX_PATH]{};
            if (!GetSystemDirectoryW(_system, MAX_PATH))
            {
                return false;
            }
            const FlintStd::wstring _base(_system);
            const FlintEngine::Array _paths{ _base + L"\\WindowsPowerShell\\v1.0\\powershell.exe", _base + L"\\cmd.exe",
                                     _base + L"\\wsl.exe", FlintStd::wstring(L"C:\\Program Files\\Git\\bin\\bash.exe") };
            const FlintEngine::Array _flags{ L" -NoLogo -NoProfile", L" /D", L"", L" --noprofile --norc -i" };
            const auto& _path = _paths.at(kind);
            auto _command = L"\"" + _path + L"\"" + _flags[kind];
            {
                Handle _in, _out;
                if (!CreatePipe(&_in.value, &input.value, nullptr, 0) ||
                    !CreatePipe(&output.value, &_out.value, nullptr, 0) ||
                    FAILED(CreatePseudoConsole(dimensions, _in.value, _out.value, 0, &console)))
                {
                    return false;
                }
            }

            reader = FlintStd::jthread(
                [this]
                {
                    char _data[8192];
                    DWORD _count;
                    while (ReadFile(output.value, _data, sizeof(_data), &_count, nullptr) && _count)
                    {
                        FlintStd::lock_guard _lock(mutex);
                        received.append(_data, _count);
                        if (received.size() > 1048576)
                        {
                            received.erase(0, 524288);
                        }
                    }
                });

            job.value = CreateJobObjectW(nullptr, nullptr);
            JOBOBJECT_EXTENDED_LIMIT_INFORMATION _limits{};
            _limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
            if (!job.value ||
                !SetInformationJobObject(job.value, JobObjectExtendedLimitInformation, &_limits, sizeof(_limits)))
            {
                return false;
            }
            SIZE_T _bytes = 0;
            InitializeProcThreadAttributeList(nullptr, 1, 0, &_bytes);
            auto _storage = FlintEngine::List<BYTE>::WithSize(_bytes);
            STARTUPINFOEXW _startup{};
            _startup.StartupInfo.cb = sizeof(_startup);
            // NOTE: Leave all three streams null so redirected editor handles do not override ConPTY.
            _startup.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
            auto& _list = _startup.lpAttributeList;
            _list = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(_storage.data());
            if (!InitializeProcThreadAttributeList(_list, 1, 0, &_bytes))
            {
                return false;
            }
            PROCESS_INFORMATION _info{};
            const bool _created =
                UpdateProcThreadAttribute(_list, 0, PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE, console, sizeof(console),
                                          nullptr, nullptr) &&
                CreateProcessW(_path.c_str(), _command.data(), nullptr, nullptr, FALSE,
                               EXTENDED_STARTUPINFO_PRESENT | CREATE_SUSPENDED, nullptr,
                               directory.Empty() ? nullptr : directory.Native().c_str(), &_startup.StartupInfo, &_info);
            DeleteProcThreadAttributeList(_list);
            if (!_created)
            {
                return false;
            }
            child.value = _info.hProcess;
            Handle _thread{ _info.hThread };
            if (!AssignProcessToJobObject(job.value, child.value) || ResumeThread(_thread.value) == DWORD(-1))
            {
                TerminateProcess(child.value, 1);
                return false;
            }
            writer = FlintStd::jthread(
                [this](FlintStd::stop_token stop)
                {
                    while (!stop.stop_requested())
                    {
                        FlintStd::string _data;
                        {
                            FlintStd::unique_lock _lock(mutex);
                            if (!ready.wait(_lock, stop, [this] { return !queued.empty(); }))
                            {
                                break;
                            }
                            _data.swap(queued);
                        }
                        DWORD _written;
                        if (!WriteFile(input.value, _data.data(), static_cast<DWORD>(_data.size()), &_written, nullptr))
                        {
                            break;
                        }
                    }
                });
            return true;
        }
#endif
    };

    Terminal::Terminal() = default;
    Terminal::~Terminal() = default;

    bool Terminal::Start(size kind, const Path& directory)
    {
#ifdef _WIN32
        auto _process = FlintStd::make_unique<Process>();
        if (kind < names.size() && _process->Launch(kind, directory))
        {
            m_process = FlintStd::move(_process);
            return true;
        }
#endif
        return false;
    }

    bool Terminal::Running() const
    {
        return m_process != nullptr;
    }

    void Terminal::Send(FlintStd::string_view bytes)
    {
#ifdef _WIN32
        if (m_process)
        {
            scroll = 0;
            FlintStd::lock_guard _lock(m_process->mutex);
            if (m_process->queued.size() + bytes.size() <= 65536)
            {
                m_process->queued.append(bytes);
                m_process->ready.notify_one();
            }
        }
#endif
    }

    bool Terminal::Poll()
    {
#ifdef _WIN32
        if (m_process)
        {
            const bool _done = WaitForSingleObject(m_process->child.value, 0) == WAIT_OBJECT_0;
            if (_done)
            {
                ClosePseudoConsole(m_process->console);
                m_process->console = nullptr;
                m_process->reader.join();
            }
            FlintStd::string _data;
            {
                FlintStd::lock_guard _lock(m_process->mutex);
                _data.swap(m_process->received);
            }
            Feed(_data);
            if (_done)
            {
                m_process.reset();
                m_cursor = false;
            }
            return _done || !_data.empty();
        }
#endif
        return false;
    }

    void Terminal::Resize(si4 columns, si4 rows)
    {
#ifdef _WIN32
        const COORD _size{ static_cast<SHORT>(FlintStd::clamp(columns, 10, 400)),
                           static_cast<SHORT>(FlintStd::clamp(rows, 2, 150)) };
        if (m_process && (m_process->dimensions.X != _size.X || m_process->dimensions.Y != _size.Y) &&
            SUCCEEDED(ResizePseudoConsole(m_process->console, _size)))
        {
            m_process->dimensions = _size;
            m_height = _size.Y;
            m_top = m_row >= m_height ? m_row - m_height + 1 : 0;
        }
#endif
    }

    namespace
    {
        size Offset(FlintStd::string_view line, size column)
        {
            size _i = 0;
            while (_i < line.size() && column)
            {
                ++_i;
                while (_i < line.size() && (line.ByteAt(_i) & 0xc0) == 0x80)
                {
                    ++_i;
                }
                --column;
            }
            return _i + column;
        }
    }

    void Terminal::Move(size row)
    {
        m_row = row;
        if (m_row >= m_top + m_height)
        {
            m_top = m_row - m_height + 1;
        }
        while (m_lines.size() <= m_row)
        {
            m_lines.emplace_back();
        }
        if (m_lines.size() > 2048)
        {
            m_lines.pop_front();
            --m_top;
            --m_row;
        }
    }

    void Terminal::Control(char code)
    {
        FlintStd::string_view _args(m_sequence);
        _args.remove_prefix(2);
        if (_args.starts_with('?'))
        {
            if (_args == "?25")
            {
                m_cursor = code == 'h';
            }
            return;
        }
        const auto _number = [](FlintStd::string_view value)
        {
            size _value = 0;
            FlintStd::from_chars(value.data(), value.data() + value.size(), _value);
            return FlintStd::min<size>(_value, 512);
        };
        const auto _value = _number(_args);
        const auto _n = FlintStd::max<size>(1, _value);
        const auto _sep = _args.find(';');
        auto& _line = m_lines[m_row];
        const auto _at = Offset(_line, m_column);
        switch (code)
        {
        case 'H':
        case 'f':
            Move(m_top + FlintStd::min(_n, m_height) - 1);
            m_column = _sep == _args.npos ? 0 : FlintStd::max<size>(1, _number(_args.substr(_sep + 1))) - 1;
            break;
        case 'A':
            Move(m_row - FlintStd::min(_n, m_row - m_top));
            break;
        case 'B':
            Move(FlintStd::min(m_row + _n, m_top + m_height - 1));
            break;
        case 'C':
            m_column = FlintStd::min<size>(512, m_column + _n);
            break;
        case 'D':
            m_column -= FlintStd::min(_n, m_column);
            break;
        case 'G':
            m_column = _n - 1;
            break;
        case 'J':
            if (_value == 2 || _value == 3)
            {
                m_lines.assign(1, "");
                m_top = m_row = m_column = 0;
                break;
            }
            m_lines.resize(m_row + 1);
            [[fallthrough]];
        case 'K':
            _line.resize(_value == 2 ? 0 : FlintStd::min(_at, _line.size()));
            break;
        case 'X':
            if (_at < _line.size())
            {
                _line.replace(_at, Offset(_line, m_column + _n) - _at, _n, ' ');
            }
            break;
        case 'n':
            if (_value == 6)
            {
                Send(FlintStd::format("\x1b[{};{}R", m_row - m_top + 1, m_column + 1));
            }
            break;
        }
    }

    void Terminal::Feed(FlintStd::string_view bytes)
    {
        if (bytes.empty())
        {
            return;
        }
        m_pending.append(bytes);
        size _i = 0;
        while (_i < m_pending.size())
        {
            const auto _c = static_cast<ui1>(m_pending.ByteAt(_i++));
            if (!m_sequence.empty())
            {
                if (m_sequence.size() == 1 && (_c == '[' || _c == ']'))
                {
                    m_sequence.AppendByte(static_cast<UTF8Byte>(_c));
                    continue;
                }
                if (m_sequence.starts_with("\x1b]"))
                {
                    if (_c != 7 && !(_c == '\\' && m_sequence.ByteAt(m_sequence.size() - 1) == 27) && m_sequence.size() < 4096)
                    {
                        m_sequence.AppendByte(static_cast<UTF8Byte>(_c));
                        continue;
                    }
                }
                else if (m_sequence.size() > 1)
                {
                    if (_c >= 0x40 && _c <= 0x7e)
                    {
                        Control(_c);
                    }
                    else if (m_sequence.size() < 128)
                    {
                        m_sequence.AppendByte(static_cast<UTF8Byte>(_c));
                        continue;
                    }
                }
                m_sequence.clear();
                continue;
            }
            if (_c == 27)
            {
                m_sequence.AppendByte(static_cast<UTF8Byte>(_c));
            }
            else if (_c == '\r')
            {
                m_column = 0;
            }
            else if (_c == '\n')
            {
                Move(m_row + 1);
            }
            else if (_c == '\b' && m_column)
            {
                --m_column;
            }
            else if (_c >= 32 && _c != 127 && (_c & 0xc0) != 0x80)
            {
                const size _length = _c < 128 ? 1 : _c < 224 ? 2 : _c < 240 ? 3 : 4;
                --_i;
                if (_i + _length > m_pending.size())
                {
                    break;
                }
                if (m_column < 1024)
                {
                    auto& _line = m_lines[m_row];
                    m_ascii &= _length == 1;
                    if (_line.size() == m_column && m_ascii)
                    {
                        _line.append(m_pending, _i, _length);
                        ++m_column;
                        _i += _length;
                        continue;
                    }
                    const auto _at = Offset(_line, m_column);
                    if (_at > _line.size())
                    {
                        _line.resize(_at, ' ');
                    }
                    _line.replace(_at, Offset(_line, m_column + 1) - _at, m_pending, _i, _length);
                    ++m_column;
                }
                _i += _length;
            }
        }
        m_pending.erase(0, _i);
    }

    UTF8Text Terminal::Line(size row, bool cursor) const
    {
        auto _line = m_lines.at(row);
        if (cursor && m_cursor && row == m_row)
        {
            const auto _at = Offset(_line, m_column);
            _line.resize(FlintStd::max(_at, _line.size()), ' ');
            _line.insert(_at, "|");
        }
        return UTF8Text(FlintStd::move(_line));
    }

    size Terminal::Count() const
    {
        return m_lines.size();
    }

    FlintStd::shared_ptr<Terminal> Terminals::Current() const
    {
        return m_sessions.empty() ? nullptr : m_sessions[m_current].terminal;
    }

    bool Terminals::Action(FlintStd::string_view id, const Path& project)
    {
        if (id == "shellNew")
        {
            auto _session = FlintStd::make_shared<Terminal>();
            m_failed = !_session->Start(m_kind, project.Empty() ? Path{} : project.Parent());
            if (!m_failed)
            {
                m_current = m_sessions.size();
                m_sessions.push_back({ _session, m_kind });
            }
        }
        else if (id == "shellKind")
        {
            m_kind = (m_kind + 1) % names.size();
            m_failed = false;
        }
        else if (id == "shellNext" && Current())
        {
            m_current = (m_current + 1) % m_sessions.size();
            m_failed = false;
        }
        else if (id == "shellStop" && Current())
        {
            Current()->Send("\x03");
        }
        else if (id == "shellClose" && Current())
        {
            m_sessions.erase(m_sessions.begin() + m_current);
            m_current = 0;
            m_failed = false;
        }
        else
        {
            return false;
        }
        return true;
    }

    UTF8Text Terminals::Label(FlintStd::string_view id) const
    {
        if (id == "shellKind")
        {
            return UTF8Text(names[m_kind]);
        }
        if (m_failed)
        {
            return UTF8Text("Launch failed. Check shell installation.");
        }
        if (!Current())
        {
            return UTF8Text("Select shell, then New");
        }
        return UTF8Text(FlintStd::format("{}/{}  {}  {}", m_current + 1, m_sessions.size(),
                                    names[m_sessions[m_current].kind], Current()->Running() ? "" : "Exited"));
    }

    bool Terminals::Poll()
    {
        bool _changed = false;
        for (auto& session : m_sessions)
        {
            _changed |= session.terminal->Poll();
        }
        return _changed;
    }
}
