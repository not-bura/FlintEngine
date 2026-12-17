#pragma once

#include "Camera3D.h"

namespace FlintEngine
{
    enum class SphereMaterial : ui4
    {
        Glass,
        Mirror,
        Matte
    };

    struct TraceScene
    {
        Camera3D camera{ 0, 0, -2.9f, 0, 0, 0.675f };
        SphereMaterial material = SphereMaterial::Glass;
        ui4 bounces = 8;
        ui4 sampleLimit = 2048;
        float apertureRadius = 0.f;
        float focusDistance = 3.53f;
        float ior = 1.5f;
        float power = 12.f;
        float lightSize = 0.46f;
        float sphereX = 0.32f;
        float sphereZ = 0.63f;
        float radius = 0.32f;

        bool IsValid() const noexcept
        {
            return std::isfinite(camera.x) && std::isfinite(camera.y) && std::isfinite(camera.z) &&
                   std::isfinite(camera.yaw) && std::isfinite(camera.pitch) && camera.verticalFov > 0.f &&
                   camera.verticalFov < 3.14f && sampleLimit > 0 && sampleLimit <= 65536 &&
                   apertureRadius >= 0.f && apertureRadius <= 0.5f && focusDistance > 0.f &&
                   std::isfinite(focusDistance) && material <= SphereMaterial::Matte && bounces >= 1 &&
                   bounces <= 32 && ior >= 1.f && ior <= 3.f && power >= 0.f && power <= 1000.f &&
                   lightSize > 0.f && lightSize <= 1.5f && radius > 0.f && radius <= 1.f &&
                   std::abs(sphereX) + radius <= 1.f && sphereZ >= -1.55f + radius &&
                   sphereZ <= 2.f - radius;
        }
    };
}
