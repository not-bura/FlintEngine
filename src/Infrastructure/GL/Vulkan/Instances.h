#pragma once
#include "Domain/Collections/Span.hpp"

#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Memory.h"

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
        float center[4]{ 0.f, 0.f, 0.f, 0.f };
        float extent[4]{ 0.f, 0.f, 0.f, 0.f };

        explicit Bounds(Span<const Vertex3D> vertices)
        {
            auto _min = vertices.front().position;
            auto _max = _min;
            for (const auto& vertex : vertices)
            {
                const auto& _p = vertex.position;
                _min.X = FlintStd::min(_min.X, _p.X);
                _min.Y = FlintStd::min(_min.Y, _p.Y);
                _min.Z = FlintStd::min(_min.Z, _p.Z);
                _max.X = FlintStd::max(_max.X, _p.X);
                _max.Y = FlintStd::max(_max.Y, _p.Y);
                _max.Z = FlintStd::max(_max.Z, _p.Z);
            }
            center[0] = (_min.X + _max.X) * 0.5f;
            center[1] = (_min.Y + _max.Y) * 0.5f;
            center[2] = (_min.Z + _max.Z) * 0.5f;
            extent[0] = (_max.X - _min.X) * 0.5f;
            extent[1] = (_max.Y - _min.Y) * 0.5f;
            extent[2] = (_max.Z - _min.Z) * 0.5f;
        }
    };

    struct InstanceData
    {
        ui4 count;
        Buffer models;
        FlintStd::unique_ptr<Buffer> staging;

        InstanceData(vk::PhysicalDevice gpu, vk::Device device, Span<const Matrix4x4> models)
            : count(ui4(models.size()))
            , models(gpu, device, models.size_bytes(),
                       vk::BufferUsageFlagBits::eStorageBuffer | vk::BufferUsageFlagBits::eTransferDst,
                       vk::MemoryPropertyFlagBits::eDeviceLocal)
        {
            staging = FlintStd::make_unique<Buffer>(
                gpu, device, models.size_bytes(), vk::BufferUsageFlagBits::eTransferSrc,
                vk::MemoryPropertyFlagBits::eHostCoherent | vk::MemoryPropertyFlagBits::eHostVisible);
            auto* _mapped = device.mapMemory(*staging->memory, 0, models.size_bytes());
            FlintStd::memcpy(_mapped, models.data(), models.size_bytes());
            device.unmapMemory(*staging->memory);
        }
    };

    struct CullConstants
    {
        Matrix4x4 view;
        Bounds bounds;
        float nearPlane;
        float farPlane;
        ui4 count;
        ui4 enabled;
    };

    static_assert(sizeof(CullConstants) == 112 && offsetof(CullConstants, nearPlane) == 96);
    static_assert(sizeof(Matrix4x4) == 64 && sizeof(VkDrawIndexedIndirectCommand) == 20);

    // NOTE: Each draw owns its visibility and indirect results even if two draws share the same models.
    struct InstanceBatch
    {
        static constexpr auto STORAGE = vk::DescriptorType::eStorageBuffer;
        vk::UniqueDescriptorPool pool;
        vk::DescriptorSet set;
        FlintStd::unique_ptr<Buffer> visible;
        UploadBuffer commands;
        ui4 capacity = 0;
        ui4 count = 0;

        InstanceBatch(vk::Device device, vk::DescriptorSetLayout layout)
        {
            vk::DescriptorPoolSize _size(STORAGE, 3);
            pool = device.createDescriptorPoolUnique({ {}, 1, 1, &_size });
            set = device.allocateDescriptorSets({ *pool, 1, &layout }).front();
        }

        void Bind(vk::Device device, vk::Buffer models, vk::Buffer visibleBuffer, vk::Buffer commandBuffer) const
        {
            const vk::DescriptorBufferInfo _buffers[]{ { models, 0, VK_WHOLE_SIZE },
                                                       { visibleBuffer, 0, VK_WHOLE_SIZE },
                                                       { commandBuffer, 0, VK_WHOLE_SIZE } };
            vk::WriteDescriptorSet _writes[3];
            for (ui4 i = 0; i < 3; ++i)
            {
                _writes[i] = vk::WriteDescriptorSet(set, i, 0, 1, STORAGE, nullptr, &_buffers[i]);
            }
            device.updateDescriptorSets(_writes, {});
        }

        void Prepare(vk::PhysicalDevice gpu, vk::Device device, const InstanceData& data, ui4 indexCount)
        {
            count = data.count;
            if (count > capacity)
            {
                visible = FlintStd::make_unique<Buffer>(gpu, device, 2ull * count * sizeof(ui4),
                                                     vk::BufferUsageFlagBits::eStorageBuffer,
                                                     vk::MemoryPropertyFlagBits::eDeviceLocal);
                capacity = count;
            }

            const VkDrawIndexedIndirectCommand _draws[]{ { indexCount, 0, 0, 0, 0 }, { indexCount, 0, 0, 0, 0 } };
            commands.Upload(gpu, device, Span<const VkDrawIndexedIndirectCommand>(_draws),
                              vk::BufferUsageFlagBits::eIndirectBuffer | vk::BufferUsageFlagBits::eStorageBuffer);
            Bind(device, *data.models.buffer, *visible->buffer, *commands.buffer);
        }
    };

    struct InstancePipeline
    {
        static constexpr auto COMPUTE = vk::ShaderStageFlagBits::eCompute;
        vk::UniqueDescriptorSetLayout layout;
        vk::UniquePipelineLayout computeLayout;
        vk::UniquePipeline pipeline;
        FlintStd::unique_ptr<Buffer> dummy;
        FlintStd::unique_ptr<InstanceBatch> direct;
        FlintEngine::List<InstanceBatch> batches;
#ifdef _DEBUG
        ui4 submitted = 0;
#endif

#ifndef FLINT_FLAT_ONLY
        void Warmup(vk::PhysicalDevice gpu, vk::Device device, vk::DescriptorSetLayout lights, vk::PipelineCache cache)
        {
            constexpr auto STAGES = COMPUTE | vk::ShaderStageFlagBits::eVertex;
            constexpr auto STORAGE_TYPE = InstanceBatch::STORAGE;
            const vk::DescriptorSetLayoutBinding _bindings[]{ { 0, STORAGE_TYPE, 1, STAGES },
                                                              { 1, STORAGE_TYPE, 1, STAGES },
                                                              { 2, STORAGE_TYPE, 1, COMPUTE } };
            layout = device.createDescriptorSetLayoutUnique({ {}, 3, _bindings });

            // NOTE: Direct draws never read the buffers but share the same vertex shader interface.
            dummy = FlintStd::make_unique<Buffer>(gpu, device, sizeof(Matrix4x4), vk::BufferUsageFlagBits::eStorageBuffer,
                                               vk::MemoryPropertyFlagBits::eDeviceLocal);
            direct = FlintStd::make_unique<InstanceBatch>(device, *layout);
            direct->Bind(device, *dummy->buffer, *dummy->buffer, *dummy->buffer);

            constexpr ui4 CODE[] =
#include "cull.comp.inc"
                ;
            const vk::DescriptorSetLayout _layouts[]{ *layout, lights };
            vk::PushConstantRange _push(COMPUTE, 0, sizeof(CullConstants));
            computeLayout = device.createPipelineLayoutUnique({ {}, 2, _layouts, 1, &_push });
            auto _module = device.createShaderModuleUnique({ {}, sizeof(CODE), CODE });
            vk::PipelineShaderStageCreateInfo _stage({}, COMPUTE, *_module, "main");
            pipeline = device.createComputePipelineUnique(cache, { {}, _stage, *computeLayout }).value;
        }

#endif
#ifdef _DEBUG
        void ReadStats(DisplayInfo& display)
        {
            display.instanceBatches = submitted;
            display.instances = display.visibleInstances = display.shadowInstances = 0;
            for (ui4 i = 0; i < submitted; ++i)
            {
                const auto& _batch = batches[i];
                VkDrawIndexedIndirectCommand _draws[2];
                FlintStd::memcpy(_draws, _batch.commands.mapped, sizeof(_draws));
                display.instances += _batch.count;
                display.visibleInstances += _draws[0].instanceCount;
                display.shadowInstances += _draws[1].instanceCount;
            }
            submitted = 0;
        }

#endif
        void Dispatch(vk::CommandBuffer cmd, vk::DescriptorSet lights, ui4 slot, const CullConstants& constants) const
        {
            const vk::DescriptorSet _sets[]{ batches[slot].set, lights };
            cmd.bindPipeline(vk::PipelineBindPoint::eCompute, *pipeline);
            cmd.bindDescriptorSets(vk::PipelineBindPoint::eCompute, *computeLayout, 0, _sets, {});
            cmd.pushConstants(*computeLayout, COMPUTE, 0, sizeof(constants), &constants);
            cmd.dispatch((constants.count + 63u) / 64u, 1, 1);
        }

        static void Finish(vk::CommandBuffer cmd)
        {
            using Stage = vk::PipelineStageFlagBits;
            using Access = vk::AccessFlagBits;
            auto _access = Access::eIndirectCommandRead | Access::eShaderRead;
            auto STAGES = Stage::eDrawIndirect | Stage::eVertexShader;
#ifdef _DEBUG
            _access |= Access::eHostRead;
            STAGES |= Stage::eHost;
#endif
            const vk::MemoryBarrier _ready(Access::eShaderWrite, _access);
            cmd.pipelineBarrier(Stage::eComputeShader, STAGES, {}, _ready, {}, {});
        }
    };
}
