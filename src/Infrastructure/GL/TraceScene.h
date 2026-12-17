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
        Camera3D m_camera{ 0, 0, -2.9f, 0, 0, 0.675f };
        SphereMaterial m_material = SphereMaterial::Glass;
        ui4 m_bounces = 8;
        ui4 m_sampleLimit = 2048;
        float m_apertureRadius = 0.f;
        float m_focusDistance = 3.53f;
        float m_ior = 1.5f;
        float m_power = 12.f;
        float m_lightSize = 0.46f;
        float m_sphereX = 0.32f;
        float m_sphereZ = 0.63f;
        float m_radius = 0.32f;

        bool IsValid() const noexcept
        {
            return std::isfinite(m_camera.m_x) && std::isfinite(m_camera.m_y) && std::isfinite(m_camera.m_z) &&
                   std::isfinite(m_camera.m_yaw) && std::isfinite(m_camera.m_pitch) && m_camera.m_verticalFov > 0.f &&
                   m_camera.m_verticalFov < 3.14f && m_sampleLimit > 0 && m_sampleLimit <= 65536 &&
                   m_apertureRadius >= 0.f && m_apertureRadius <= 0.5f && m_focusDistance > 0.f &&
                   std::isfinite(m_focusDistance) && m_material <= SphereMaterial::Matte && m_bounces >= 1 &&
                   m_bounces <= 32 && m_ior >= 1.f && m_ior <= 3.f && m_power >= 0.f && m_power <= 1000.f &&
                   m_lightSize > 0.f && m_lightSize <= 1.5f && m_radius > 0.f && m_radius <= 1.f &&
                   std::abs(m_sphereX) + m_radius <= 1.f && m_sphereZ >= -1.55f + m_radius &&
                   m_sphereZ <= 2.f - m_radius;
        }
    };
}
