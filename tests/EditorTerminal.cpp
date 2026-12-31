#include "Domain/Std/Text.h"
#include "Domain/Std/Thread.h"
#include "Domain/Std/Time.h"

#include "Terminal.h"
#include <thread>

using namespace FlintEngine::Editor;

int main()
{
    Terminals _shells;
    _shells.Action("shellNew", {});
    if (!_shells.Current())
    {
        return 4;
    }
    _shells.Current()->Send("Write-Output ('power' + '_ok')\r");
    _shells.Action("shellKind", {});
    _shells.Action("shellNew", {});
    auto _shell = _shells.Current();
    if (!_shell)
    {
        return 1;
    }
    _shell->Resize(80, 12);
    _shell->Send("set FLINT_TEST=terminal\r");
    _shell->Send("echo %FLINT_TEST%_ok\r");
    for (si4 i = 0; i < 300; ++i)
    {
        _shells.Poll();
        for (size row = 0; row < _shell->Count(); ++row)
        {
            const auto _line = _shell->Line(row);
            if (_line.View().find("terminal_ok") != FlintEngine::UTF8StringView::NPOS)
            {
                _shell->Send("exit\r");
                for (si4 j = 0; j < 200 && _shell->Running(); ++j)
                {
                    FlintStd::this_thread::sleep_for(FlintStd::chrono::milliseconds(10));
                    _shells.Poll();
                }
                if (_shell->Running())
                {
                    return 3;
                }
                _shells.Action("shellClose", {});
                auto _power = _shells.Current();
                for (si4 j = 0; j < 500; ++j)
                {
                    _shells.Poll();
                    for (size k = 0; k < _power->Count(); ++k)
                    {
                        const auto _output = _power->Line(k);
                        if (_output.View().find("power_ok") != FlintEngine::UTF8StringView::NPOS)
                        {
                            _power.reset();
                            _shells.Action("shellClose", {});
                            return _shells.Current() ? 6 : 0;
                        }
                    }
                    FlintStd::this_thread::sleep_for(FlintStd::chrono::milliseconds(10));
                }
                return 5;
            }
        }
        FlintStd::this_thread::sleep_for(FlintStd::chrono::milliseconds(10));
    }
    return 2;
}
