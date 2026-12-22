#pragma once

#include "Domain/Std/Containers.h"
#include "Domain/Std/Filesystem.h"
#include "Domain/Std/Math.h"
#include "Domain/Std/Memory.h"

#include <filesystem>
#include "Infrastructure/GL/Camera3D.h"
#include "Infrastructure/GL/TraceScene.h"

namespace FlintEngine::Presentation
{
    struct TraceSettings
    {
        Camera3D camera{};
        FlintEngine::Array<sf4, 14> parameters{};
        ui4 sampleLimit = 1;
        FlintStd::shared_ptr<const FlintEngine::List<ui4>> kernel;
        void Load(const FlintStd::filesystem::path& path);
        TraceScene Dispatch() const;
        bool IsValid() const noexcept
        {
            return FlintStd::isfinite(camera.x) && FlintStd::isfinite(camera.y) && FlintStd::isfinite(camera.z) &&
                   FlintStd::isfinite(camera.yaw) && FlintStd::isfinite(camera.pitch) && camera.verticalFov > 0.f &&
                   camera.verticalFov < 3.14f && sampleLimit > 0 && sampleLimit <= 65536;
        }
    };
}
