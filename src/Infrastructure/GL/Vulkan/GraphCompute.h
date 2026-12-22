#pragma once

#include "Domain/Std/Containers.h"

#include <span>
#include <vulkan/vulkan.hpp>
#include "Domain/Type.h"

namespace FlintEngine::Vulkan
{
    struct GraphCompute
    {
        static constexpr auto stage = vk::ShaderStageFlagBits::eCompute;
        static constexpr auto texture = vk::DescriptorType::eCombinedImageSampler;
        static constexpr auto storage = vk::DescriptorType::eStorageImage;
        vk::UniqueDescriptorSetLayout sets;
        vk::UniquePipelineLayout layout;

        struct Bindings
        {
            vk::UniqueDescriptorPool pool;
            vk::DescriptorSet set;

            void Update(vk::Device device, vk::DescriptorSetLayout layout, vk::Sampler sampler,
                        const vk::ImageView (&sources)[3], vk::ImageView target)
            {
                if (!pool)
                {
                    const vk::DescriptorPoolSize _sizes[]{ { texture, 3 }, { storage, 1 } };
                    pool = device.createDescriptorPoolUnique({ {}, 1, 2, _sizes });
                    set = device.allocateDescriptorSets({ *pool, 1, &layout }).front();
                }

                vk::DescriptorImageInfo _images[4];
                vk::WriteDescriptorSet _writes[4];
                for (ui4 i = 0; i < 3; ++i)
                {
                    _images[i] = vk::DescriptorImageInfo(sampler, sources[i], vk::ImageLayout::eShaderReadOnlyOptimal);
                    _writes[i] = vk::WriteDescriptorSet(set, i, 0, 1, texture, &_images[i]);
                }
                _images[3] = vk::DescriptorImageInfo({}, target, vk::ImageLayout::eGeneral);
                _writes[3] = vk::WriteDescriptorSet(set, 3, 0, 1, storage, &_images[3]);
                device.updateDescriptorSets(_writes, {});
            }
        };

        vk::UniquePipeline Create(vk::Device device, vk::PipelineCache cache, FlintStd::span<const ui4> code)
        {
            if (!layout)
            {
                const vk::DescriptorSetLayoutBinding _bindings[]{
                    { 0, texture, 1, stage }, { 1, texture, 1, stage }, { 2, texture, 1, stage }, { 3, storage, 1, stage }
                };
                sets = device.createDescriptorSetLayoutUnique({ {}, 4, _bindings });
                const vk::PushConstantRange _push(stage, 0, 16);
                layout = device.createPipelineLayoutUnique({ {}, 1, &*sets, 1, &_push });
            }

            auto _module = device.createShaderModuleUnique({ {}, code.size_bytes(), code.data() });
            const vk::PipelineShaderStageCreateInfo _stage({}, stage, *_module, "main");
            return device.createComputePipelineUnique(cache, { {}, _stage, *layout }).value;
        }

        void Dispatch(vk::CommandBuffer cmd, vk::Pipeline pipeline, vk::DescriptorSet set, const float* parameters,
                      vk::Extent2D extent) const
        {
            cmd.bindPipeline(vk::PipelineBindPoint::eCompute, pipeline);
            cmd.bindDescriptorSets(vk::PipelineBindPoint::eCompute, *layout, 0, set, {});
            cmd.pushConstants(*layout, stage, 0, 16, parameters);
            cmd.dispatch((extent.width + 7) / 8, (extent.height + 7) / 8, 1);
        }
    };
}
