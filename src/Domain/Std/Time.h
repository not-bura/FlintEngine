#pragma once

#include <chrono>
#include <ratio>

namespace FlintStd
{
    namespace chrono
    {
        using std::chrono::duration;
        using std::chrono::duration_cast;
        using std::chrono::high_resolution_clock;
        using std::chrono::milliseconds;
        using std::chrono::seconds;
        using std::chrono::steady_clock;
    }
    using std::micro;
    using std::milli;
    using std::nano;
}
