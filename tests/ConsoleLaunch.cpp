#include "Domain/Std/Text.h"

#include <windows.h>
#include <string>

int wmain(int count, wchar_t** args)
{
    if (count != 2)
    {
        return 1;
    }
    STARTUPINFOW _startup{};
    _startup.cb = sizeof(_startup);
    _startup.dwFlags = STARTF_USESHOWWINDOW;
    _startup.wShowWindow = SW_HIDE;
    PROCESS_INFORMATION _child{};
    if (!CreateProcessW(args[1], nullptr, nullptr, nullptr, FALSE, CREATE_NEW_CONSOLE,
                        nullptr, nullptr, &_startup, &_child))
    {
        return 2;
    }
    CloseHandle(_child.hThread);
    // NOTE: Joining too early would change the process count observed by the CLI.
    if (WaitForSingleObject(_child.hProcess, 1000) != WAIT_TIMEOUT)
    {
        return 3;
    }
    FreeConsole();
    if (!AttachConsole(_child.dwProcessId))
    {
        return 4;
    }
    const auto _output = CreateFileW(L"CONOUT$", GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                     nullptr, OPEN_EXISTING, 0, nullptr);
    const auto _input = CreateFileW(L"CONIN$", GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE,
                                    nullptr, OPEN_EXISTING, 0, nullptr);
    const auto _contains = [&](FlintStd::wstring_view needle)
    {
        FlintStd::wstring _text(4096, L' ');
        DWORD _read{};
        return ReadConsoleOutputCharacterW(_output, _text.data(), static_cast<DWORD>(_text.size()),
                                           { 0, 0 }, &_read) && _text.find(needle) != FlintStd::wstring::npos;
    };
    const auto _send = [&](FlintStd::wstring_view line)
    {
        for (const auto character : line)
        {
            INPUT_RECORD _event{};
            _event.EventType = KEY_EVENT;
            auto& _key = _event.Event.KeyEvent;
            _key.bKeyDown = TRUE;
            _key.wRepeatCount = 1;
            _key.uChar.UnicodeChar = character;
            _key.wVirtualKeyCode = character == L'\r' ? VK_RETURN : LOBYTE(VkKeyScanW(character));
            DWORD _written{};
            if (!WriteConsoleInputW(_input, &_event, 1, &_written))
            {
                return false;
            }
        }
        return true;
    };
    const bool _prompt = _contains(L"flint>");
    _send(L"ui check\r");
    for (int i = 0; i < 100 && !_contains(L"OK:"); ++i)
    {
        Sleep(20);
    }
    const bool _check = _contains(L"OK:");
    _send(L"exit\r");
    const bool _closed = WaitForSingleObject(_child.hProcess, 3000) == WAIT_OBJECT_0;
    CloseHandle(_input);
    CloseHandle(_output);
    CloseHandle(_child.hProcess);
    return !_prompt ? 5 : !_check ? 6 : !_closed ? 7 : 0;
}
