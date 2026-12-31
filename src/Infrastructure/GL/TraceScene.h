#pragma once
#include "Domain/Std/Containers.h"
#include "Domain/Std/Memory.h"

#include "Domain/Type.h"
#include <array>
#include <memory>
#include <vector>

namespace FlintEngine
{
    struct TraceScene
    {
        FlintStd::shared_ptr<const FlintEngine::List<ui4>> kernel;
        FlintEngine::Array<ui4, 28> parameters = decltype(parameters)::Filled(0);
        ui4 sampleWord = 0;
        ui4 sampleLimit = 0;

        bool IsValid() const noexcept
        {
            return kernel && !kernel->empty() && sampleWord < parameters.size() && sampleLimit > 0 &&
                   sampleLimit <= 65536;
        }
    };
}
