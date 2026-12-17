#include "CornellSample.h"
#include <cstdio>
#include <cstring>

namespace FlintEngine::Samples
{
    bool HandleCornellKey(TraceScene& trace, ui4 key)
    {
        switch (key)
        {
        case 'M':
            trace.material = trace.material == SphereMaterial::Glass    ? SphereMaterial::Mirror
                               : trace.material == SphereMaterial::Mirror ? SphereMaterial::Matte
                                                                            : SphereMaterial::Glass;
            break;
        case 'U':
            trace.ior = trace.ior == 1.5f ? 1.33f : trace.ior == 1.33f ? 2.4f : 1.5f;
            break;
        case 'O':
            trace.apertureRadius = trace.apertureRadius == 0.f ? 0.15f : 0.f;
            break;
        case 'Y':
            trace.sampleLimit = trace.sampleLimit == 2048 ? 1 : trace.sampleLimit == 1 ? 64 : 2048;
            break;
        case 'I':
            trace.bounces = trace.bounces == 8 ? 1 : trace.bounces == 1 ? 4 : 8;
            break;
        case 'J':
            trace.power = trace.power == 12.f ? 25.f : 12.f;
            break;
        case 'L':
            trace.lightSize = trace.lightSize == 0.46f ? 0.75f : 0.46f;
            break;
        default:
            return false;
        }
        return true;
    }

#ifdef _DEBUG
    void ShowCornell(HWND window, const TraceScene& trace, const DisplayInfo& display, float exposure)
    {
        constexpr const char* _names[]{ "Glass", "Mirror", "Matte" };
        char _title[256];
        std::snprintf(_title, sizeof(_title),
                      "FlintEngine Window | Cornell | %s | %u/%u spp | %u diffuse | IOR %.2f | Lens "
                      "%.2f | %ux%u | %+.1f EV",
                      _names[ui4(trace.material)], display.traceSamples, trace.sampleLimit, trace.bounces,
                      trace.ior, trace.apertureRadius, display.sceneWidth, display.sceneHeight, exposure);
        if (display.timings.valid)
        {
            const auto _length = std::strlen(_title);
            std::snprintf(_title + _length, sizeof(_title) - _length, " | Trace %.2f ms", display.timings.sceneMs);
        }
        SetWindowTextA(window, _title);
    }
#endif
}
