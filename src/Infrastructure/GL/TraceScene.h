#pragma once
#include "Domain/Type.h"
#include <array>
#include <memory>
#include <vector>

namespace FlintEngine
{
    struct TraceScene
    {
        std::shared_ptr<const std::vector<ui4>> kernel;
        std::array<ui4, 28> parameters{};
        ui4 sampleWord{};
        ui4 sampleLimit{};

        bool IsValid() const noexcept
        {
            return kernel && !kernel->empty() && sampleWord < parameters.size() && sampleLimit > 0 &&
                   sampleLimit <= 65536;
        }
    };
}
