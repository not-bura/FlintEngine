#include "Batch.h"
#include <iostream>
#include <fcntl.h>
#include <io.h>
#include <memory>
#include <string>
#include <windows.h>
#include <shellapi.h>

namespace
{
    bool OwnsConsole()
    {
        DWORD _mode{};
        DWORD _processes[2]{};
        return GetConsoleMode(GetStdHandle(STD_INPUT_HANDLE), &_mode) &&
               GetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), &_mode) &&
               GetConsoleProcessList(_processes, 2) == 1 && _processes[0] == GetCurrentProcessId();
    }

    int Prompt()
    {
        std::cout << "Flint Engine | help for commands, exit to close\n";
        DWORD _mode{};
        if (GetConsoleMode(GetStdHandle(STD_INPUT_HANDLE), &_mode))
        {
            _setmode(_fileno(stdin), _O_U16TEXT);
        }
        std::wstring _line;
        while (std::cout << "flint> " << std::flush && std::getline(std::wcin, _line))
        {
            const auto _command = L"cli " + _line;
            int _count = 0;
            const auto _args = CommandLineToArgvW(_command.c_str(), &_count);
            if (!_args)
            {
                std::cerr << "Cannot parse command\n";
                continue;
            }
            const std::unique_ptr<void, decltype(&LocalFree)> _owner(_args, LocalFree);
            if (_count < 2)
            {
                continue;
            }
            const std::wstring_view _verb(_args[1]);
            if (_count == 2 && (_verb == L"exit" || _verb == L"quit"))
            {
                break;
            }
            FlintEngine::Editor::RunBatch(_count == 2 && _verb == L"help" ? 1 : _count, _args);
        }
        return 0;
    }
}

int wmain(int count, wchar_t** args)
{
    if ((count == 1 && OwnsConsole()) || (count == 2 && std::wstring_view(args[1]) == L"--interactive"))
    {
        return Prompt();
    }
    return FlintEngine::Editor::RunBatch(count, args);
}
