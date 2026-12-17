#pragma once

#include "Buffer.h"
#include "../Renderer3D.h"
#include "../GraphicsSettings.h"
#include <array>
#include <memory>
#include <vector>

namespace FlintEngine::Vulkan
{
    struct Bounds
    {
        float m_center[4]{};
        float m_extent[4]{};

        explicit Bounds(std::span<const Vertex3D> vertices)
        {
            auto _min = vertices.front().m_position;
            auto _max = _min;
            for (const auto& vertex : vertices)
            {
                const auto& _p = vertex.m_position;
                _min.X = std::min(_min.X, _p.X);
                _min.Y = std::min(_min.Y, _p.Y);
                _min.Z = std::min(_min.Z, _p.Z);
                _max.X = std::max(_max.X, _p.X);
                _max.Y = std::max(_max.Y, _p.Y);
                _max.Z = std::max(_max.Z, _p.Z);
            }
            m_center[0] = (_min.X + _max.X) * 0.5f;
            m_center[1] = (_min.Y + _max.Y) * 0.5f;
            m_center[2] = (_min.Z + _max.Z) * 0.5f;
            m_extent[0] = (_max.X - _min.X) * 0.5f;
            m_extent[1] = (_max.Y - _min.Y) * 0.5f;
            m_extent[2] = (_max.Z - _min.Z) * 0.5f;
        }
    };

    struct InstanceData
    {
        ui4 m_count;
        Buffer m_models;
        std::unique_ptr<Buffer> m_staging;

        InstanceData(vk::PhysicalDevice gpu, vk::Device device, std::span<const Matrix4x4> models)
            : m_count(ui4(models.size()))
            , m_models(gpu, device, models.size_bytes(),
                       vk::BufferUsageFlagBits::eStorageBuffer | vk::BufferUsageFlagBits::eTransferDst,
                       vk::MemoryPropertyFlagBits::eDeviceLocal)
        {
            m_staging = std::make_unique<Buffer>(
                gpu, device, models.size_bytes(), vk::BufferUsageFlagBits::eTransferSrc,
                vk::MemoryPropertyFlagBits::eHostCoherent | vk::MemoryPropertyFlagBits::eHostVisible);
            auto* _mapped = device.mapMemory(*m_staging->m_memory, 0, models.size_bytes());
            std::memcpy(_mapped, models.data(), models.size_bytes());
            device.unmapMemory(*m_staging->m_memory);
        }
    };

    struct CullConstants
    {
        Matrix4x4 m_view;
        Bounds m_bounds;
        float m_near;
        float m_far;
        ui4 m_count;
        ui4 m_enabled;
    };

    static_assert(sizeof(CullConstants) == 112 && offsetof(CullConstants, m_near) == 96);
    static_assert(sizeof(Matrix4x4) == 64 && sizeof(VkDrawIndexedIndirectCommand) == 20);

    // NOTE: Each draw owns its visibility and indirect results even if two draws share the same models.
    struct InstanceBatch
    {
        static constexpr auto storage = vk::DescriptorType::eStorageBuffer;
        vk::UniqueDescriptorPool m_pool;
        vk::DescriptorSet m_set;
        std::unique_ptr<Buffer> m_visible;
        UploadBuffer m_commands;
        ui4 m_capacity = 0;
        ui4 m_count = 0;

        InstanceBatch(vk::Device device, vk::DescriptorSetLayout layout)
        {
            vk::DescriptorPoolSize _size(storage, 3);
            m_pool = device.createDescriptorPoolUnique({ {}, 1, 1, &_size });
            m_set = device.allocateDescriptorSets({ *m_pool, 1, &layout }).front();
        }

        void Bind(vk::Device device, vk::Buffer models, vk::Buffer visible, vk::Buffer commands) const
        {
            const vk::DescriptorBufferInfo _buffers[]{ { models, 0, VK_WHOLE_SIZE },
                                                       { visible, 0, VK_WHOLE_SIZE },
                                                       { commands, 0, VK_WHOLE_SIZE } };
            vk::WriteDescriptorSet _writes[3];
            for (ui4 i = 0; i < 3; ++i)
            {
                _writes[i] = vk::WriteDescriptorSet(m_set, i, 0, 1, storage, nullptr, &_buffers[i]);
            }
            device.updateDescriptorSets(_writes, {});
        }

        void Prepare(vk::PhysicalDevice gpu, vk::Device device, const InstanceData& data, ui4 indexCount)
        {
            m_count = data.m_count;
            if (m_count > m_capacity)
            {
                m_visible = std::make_unique<Buffer>(gpu, device, 2ull * m_count * sizeof(ui4),
                                                     vk::BufferUsageFlagBits::eStorageBuffer,
                                                     vk::MemoryPropertyFlagBits::eDeviceLocal);
                m_capacity = m_count;
            }

            const VkDrawIndexedIndirectCommand _draws[]{ { indexCount, 0, 0, 0, 0 }, { indexCount, 0, 0, 0, 0 } };
            m_commands.Upload(gpu, device, std::span<const VkDrawIndexedIndirectCommand>(_draws),
                              vk::BufferUsageFlagBits::eIndirectBuffer | vk::BufferUsageFlagBits::eStorageBuffer);
            Bind(device, *data.m_models.m_buffer, *m_visible->m_buffer, *m_commands.m_buffer);
        }
    };

    struct InstancePipeline
    {
        static constexpr auto compute = vk::ShaderStageFlagBits::eCompute;
        vk::UniqueDescriptorSetLayout m_layout;
        vk::UniquePipelineLayout m_computeLayout;
        vk::UniquePipeline m_pipeline;
        std::unique_ptr<Buffer> m_dummy;
        std::unique_ptr<InstanceBatch> m_direct;
        std::vector<InstanceBatch> m_batches;
#ifdef _DEBUG
        ui4 m_submitted = 0;
#endif

        void Warmup(vk::PhysicalDevice gpu, vk::Device device, vk::DescriptorSetLayout lights, vk::PipelineCache cache)
        {
            constexpr auto _stages = compute | vk::ShaderStageFlagBits::eVertex;
            constexpr auto _storage = InstanceBatch::storage;
            const vk::DescriptorSetLayoutBinding _bindings[]{ { 0, _storage, 1, _stages },
                                                              { 1, _storage, 1, _stages },
                                                              { 2, _storage, 1, compute } };
            m_layout = device.createDescriptorSetLayoutUnique({ {}, 3, _bindings });

            // NOTE: Direct draws never read the buffers but share the same vertex shader interface.
            m_dummy = std::make_unique<Buffer>(gpu, device, sizeof(Matrix4x4), vk::BufferUsageFlagBits::eStorageBuffer,
                                               vk::MemoryPropertyFlagBits::eDeviceLocal);
            m_direct = std::make_unique<InstanceBatch>(device, *m_layout);
            m_direct->Bind(device, *m_dummy->m_buffer, *m_dummy->m_buffer, *m_dummy->m_buffer);

            constexpr ui4 _code[] =
#include "cull.comp.inc"
                ;
            const vk::DescriptorSetLayout _layouts[]{ *m_layout, lights };
            vk::PushConstantRange _push(compute, 0, sizeof(CullConstants));
            m_computeLayout = device.createPipelineLayoutUnique({ {}, 2, _layouts, 1, &_push });
            auto _module = device.createShaderModuleUnique({ {}, sizeof(_code), _code });
            vk::PipelineShaderStageCreateInfo _stage({}, compute, *_module, "main");
            m_pipeline = device.createComputePipelineUnique(cache, { {}, _stage, *m_computeLayout }).value;
        }

#ifdef _DEBUG
        void ReadStats(DisplayInfo& display)
        {
            display.m_instanceBatches = m_submitted;
            display.m_instances = display.m_visibleInstances = display.m_shadowInstances = 0;
            for (ui4 i = 0; i < m_submitted; ++i)
            {
                const auto& _batch = m_batches[i];
                VkDrawIndexedIndirectCommand _draws[2];
                std::memcpy(_draws, _batch.m_commands.m_mapped, sizeof(_draws));
                display.m_instances += _batch.m_count;
                display.m_visibleInstances += _draws[0].instanceCount;
                display.m_shadowInstances += _draws[1].instanceCount;
            }
            m_submitted = 0;
        }

#endif
        void Dispatch(vk::CommandBuffer cmd, vk::DescriptorSet lights, ui4 slot, const CullConstants& constants) const
        {
            const vk::DescriptorSet _sets[]{ m_batches[slot].m_set, lights };
            cmd.bindPipeline(vk::PipelineBindPoint::eCompute, *m_pipeline);
            cmd.bindDescriptorSets(vk::PipelineBindPoint::eCompute, *m_computeLayout, 0, _sets, {});
            cmd.pushConstants(*m_computeLayout, compute, 0, sizeof(constants), &constants);
            cmd.dispatch((constants.m_count + 63u) / 64u, 1, 1);
        }

        static void Finish(vk::CommandBuffer cmd)
        {
            using Stage = vk::PipelineStageFlagBits;
            using Access = vk::AccessFlagBits;
            auto _access = Access::eIndirectCommandRead | Access::eShaderRead;
            auto _stages = Stage::eDrawIndirect | Stage::eVertexShader;
#ifdef _DEBUG
            _access |= Access::eHostRead;
            _stages |= Stage::eHost;
#endif
            const vk::MemoryBarrier _ready(Access::eShaderWrite, _access);
            cmd.pipelineBarrier(Stage::eComputeShader, _stages, {}, _ready, {}, {});
        }
    };
}
