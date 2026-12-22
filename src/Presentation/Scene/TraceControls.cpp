#include "Domain/Std/Memory.h"
#include "Domain/Std/Text.h"

#include "TraceControls.h"
#include <cstdio>
#include <cstring>

namespace FlintEngine::Presentation
{
#ifdef _DEBUG
    void ShowTrace(HWND window, const TraceSettings& trace, const DisplayInfo& display, float exposure)
    {
        char _title[256];
        FlintStd::snprintf(_title, sizeof(_title), "FlintEngine Window | Trace | %u/%u spp | %ux%u | %+.1f EV",
                      display.traceSamples, trace.sampleLimit, display.sceneWidth, display.sceneHeight, exposure);
        if (display.timings.valid)
        {
            const auto _length = FlintStd::strlen(_title);
            FlintStd::snprintf(_title + _length, sizeof(_title) - _length, " | Trace %.2f ms", display.timings.sceneMs);
        }
        SetWindowTextA(window, _title);
    }
#endif
}
