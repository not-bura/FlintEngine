#pragma once

#include "Domain/Std/Containers.h"

#include "../GraphicsSettings.h"
#include "../RenderGraph.h"
#include <vulkan/vulkan.hpp>
#include <array>

namespace FlintEngine::Vulkan
{
    class FrameTimer
    {
    private:
        using Field = float GpuTimings::*;
        // NOTE: Start, upload, culling and one boundary per render graph step.
        static constexpr ui4 CAPACITY = 3 + ui4(RenderGraph::Plan{}.steps.size());
        vk::UniqueQueryPool m_pool;
        FlintEngine::Array<Field, CAPACITY> m_fields = decltype(m_fields)::Filled(nullptr);
        ui4 m_count = 0;
        ui8 m_mask = 0;
        double m_msPerTick = 0;

    public:
        void Initialize(vk::PhysicalDevice gpu, vk::Device device, ui4 family)
        {
            const auto _bits = gpu.getQueueFamilyProperties()[family].timestampValidBits;
            if (!_bits)
            {
                return;
            }

            m_mask = ~ui8(0) >> (64 - _bits);
            m_msPerTick = gpu.getProperties().limits.timestampPeriod * 1e-6;
            m_pool = device.createQueryPoolUnique({ {}, vk::QueryType::eTimestamp, CAPACITY });
        }

        void Begin(vk::CommandBuffer cmd, bool enabled)
        {
            m_count = 0;
            if (enabled && m_pool)
            {
                cmd.resetQueryPool(*m_pool, 0, CAPACITY);
                cmd.writeTimestamp(vk::PipelineStageFlagBits::eTopOfPipe, *m_pool, m_count++);
            }
        }

        void Mark(vk::CommandBuffer cmd, Field field)
        {
            if (m_count)
            {
                m_fields[m_count] = field;
                cmd.writeTimestamp(vk::PipelineStageFlagBits::eBottomOfPipe, *m_pool, m_count++);
            }
        }

        void EndPass(vk::CommandBuffer cmd, RenderGraph::Pass pass)
        {
            using RenderGraph::Pass;
            switch (pass)
            {
            case Pass::ShadowMap:
                Mark(cmd, &GpuTimings::shadowMs);
                break;
            case Pass::PathTrace:
            case Pass::Scene:
            case Pass::Geometry:
                Mark(cmd, &GpuTimings::sceneMs);
                break;
            case Pass::Lighting:
                Mark(cmd, &GpuTimings::lightingMs);
                break;
            case Pass::PostProcess:
                Mark(cmd, &GpuTimings::postMs);
                break;
            case Pass::BloomHorizontal:
            case Pass::BloomVertical:
                Mark(cmd, &GpuTimings::bloomMs);
                break;
            case Pass::Composite:
            case Pass::Present:
                Mark(cmd, &GpuTimings::compositeMs);
                break;
            }
        }

        // NOTE: Read once after the existing frame fence, without a second GPU wait.
        void Read(vk::Device device, GpuTimings& timings)
        {
            timings = {};
            if (!m_count)
            {
                return;
            }

            ui8 _ticks[CAPACITY];
            const auto _count = m_count;
            m_count = 0;
            if (vkGetQueryPoolResults(device, *m_pool, 0, _count, sizeof(_ticks), _ticks, sizeof(ui8),
                                      VK_QUERY_RESULT_64_BIT) != VK_SUCCESS)
            {
                return;
            }

            for (ui4 i = 1; i < _count; ++i)
            {
                const float _ms = float(((_ticks[i] - _ticks[i - 1]) & m_mask) * m_msPerTick);
                timings.*m_fields[i] += _ms;
                timings.frameMs += _ms;
            }
            timings.valid = true;
        }
    };
}
