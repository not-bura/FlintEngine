#include "Domain/Std/Streams.h"

#include <windows.h>
#include <iostream>
#include "CUI.h"

using namespace FlintEngine;

CUI::CUI()
{
    // 標準入出力をコンソールに再リダイレクト
    FILE* file;
    freopen_s(&file, "CONOUT$", "w", stdout);
    freopen_s(&file, "CONOUT$", "w", stderr);
    freopen_s(&file, "CONIN$",  "r", stdin);

    // C++のストリーム（coutなど）を同期させる
    FlintStd::ios_base::sync_with_stdio();

    FlintStd::cout << FlintStd::endl;
}

CUI::~CUI()
{
    HWND hwndConsole = GetConsoleWindow();
    if (hwndConsole)
    {
        PostMessage(hwndConsole, WM_KEYDOWN, VK_RETURN, 0);
    }
}

bool CUI::Start(CUI* out)
{
    // 親プロセスのコンソールに接続を試みる
    if (false == AttachConsole(ATTACH_PARENT_PROCESS))
    {
        return false;
    }

    *out = CUI{};
    return true;
}

void CUI::WriteLine(const char* source) const
{
    FlintStd::cout << source << FlintStd::endl;
}

void CUI::Pause() const
{
    FlintStd::cout << system("pause");
}
