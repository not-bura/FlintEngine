#pragma once

#include <filesystem>
#include "Infrastructure/GL/Camera3D.h"
#include "Infrastructure/GL/TraceScene.h"

namespace FlintEngine::Presentation
{
    struct TraceSettings
    {
        Camera3D camera{};
        std::array<sf4, 14> parameters{};
        ui4 sampleLimit = 1;
        std::shared_ptr<const std::vector<ui4>> kernel;
        void Load(const std::filesystem::path& path);
        TraceScene Dispatch() const;
        bool IsValid() const noexcept
        {
            return std::isfinite(camera.x) && std::isfinite(camera.y) && std::isfinite(camera.z) &&
                   std::isfinite(camera.yaw) && std::isfinite(camera.pitch) && camera.verticalFov > 0.f &&
                   camera.verticalFov < 3.14f && sampleLimit > 0 && sampleLimit <= 65536;
        }
    };
}
