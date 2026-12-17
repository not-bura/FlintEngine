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
            trace.m_material = trace.m_material == SphereMaterial::Glass    ? SphereMaterial::Mirror
                               : trace.m_material == SphereMaterial::Mirror ? SphereMaterial::Matte
                                                                            : SphereMaterial::Glass;
            break;
        case 'U':
            trace.m_ior = trace.m_ior == 1.5f ? 1.33f : trace.m_ior == 1.33f ? 2.4f : 1.5f;
            break;
        case 'O':
            trace.m_apertureRadius = trace.m_apertureRadius == 0.f ? 0.15f : 0.f;
            break;
        case 'Y':
            trace.m_sampleLimit = trace.m_sampleLimit == 2048 ? 1 : trace.m_sampleLimit == 1 ? 64 : 2048;
            break;
        case 'I':
            trace.m_bounces = trace.m_bounces == 8 ? 1 : trace.m_bounces == 1 ? 4 : 8;
            break;
        case 'J':
            trace.m_power = trace.m_power == 12.f ? 25.f : 12.f;
            break;
        case 'L':
            trace.m_lightSize = trace.m_lightSize == 0.46f ? 0.75f : 0.46f;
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
                      _names[ui4(trace.m_material)], display.m_traceSamples, trace.m_sampleLimit, trace.m_bounces,
                      trace.m_ior, trace.m_apertureRadius, display.m_sceneWidth, display.m_sceneHeight, exposure);
        if (display.m_timings.m_valid)
        {
            const auto _length = std::strlen(_title);
            std::snprintf(_title + _length, sizeof(_title) - _length, " | Trace %.2f ms", display.m_timings.m_sceneMs);
        }
        SetWindowTextA(window, _title);
    }
#endif
}
