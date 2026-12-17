#pragma once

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
        vk::UniqueDescriptorSetLayout m_sets;
        vk::UniquePipelineLayout m_layout;

        struct Bindings
        {
            vk::UniqueDescriptorPool m_pool;
            vk::DescriptorSet m_set;

            void Update(vk::Device device, vk::DescriptorSetLayout layout, vk::Sampler sampler,
                        const vk::ImageView (&sources)[3], vk::ImageView target)
            {
                if (!m_pool)
                {
                    const vk::DescriptorPoolSize _sizes[]{ { texture, 3 }, { storage, 1 } };
                    m_pool = device.createDescriptorPoolUnique({ {}, 1, 2, _sizes });
                    m_set = device.allocateDescriptorSets({ *m_pool, 1, &layout }).front();
                }

                vk::DescriptorImageInfo _images[4];
                vk::WriteDescriptorSet _writes[4];
                for (ui4 i = 0; i < 3; ++i)
                {
                    _images[i] = vk::DescriptorImageInfo(sampler, sources[i], vk::ImageLayout::eShaderReadOnlyOptimal);
                    _writes[i] = vk::WriteDescriptorSet(m_set, i, 0, 1, texture, &_images[i]);
                }
                _images[3] = vk::DescriptorImageInfo({}, target, vk::ImageLayout::eGeneral);
                _writes[3] = vk::WriteDescriptorSet(m_set, 3, 0, 1, storage, &_images[3]);
                device.updateDescriptorSets(_writes, {});
            }
        };

        vk::UniquePipeline Create(vk::Device device, vk::PipelineCache cache, std::span<const ui4> code)
        {
            if (!m_layout)
            {
                const vk::DescriptorSetLayoutBinding _bindings[]{
                    { 0, texture, 1, stage }, { 1, texture, 1, stage }, { 2, texture, 1, stage }, { 3, storage, 1, stage }
                };
                m_sets = device.createDescriptorSetLayoutUnique({ {}, 4, _bindings });
                const vk::PushConstantRange _push(stage, 0, 16);
                m_layout = device.createPipelineLayoutUnique({ {}, 1, &*m_sets, 1, &_push });
            }

            auto _module = device.createShaderModuleUnique({ {}, code.size_bytes(), code.data() });
            const vk::PipelineShaderStageCreateInfo _stage({}, stage, *_module, "main");
            return device.createComputePipelineUnique(cache, { {}, _stage, *m_layout }).value;
        }

        void Dispatch(vk::CommandBuffer cmd, vk::Pipeline pipeline, vk::DescriptorSet set, const float* parameters,
                      vk::Extent2D extent) const
        {
            cmd.bindPipeline(vk::PipelineBindPoint::eCompute, pipeline);
            cmd.bindDescriptorSets(vk::PipelineBindPoint::eCompute, *m_layout, 0, set, {});
            cmd.pushConstants(*m_layout, stage, 0, 16, parameters);
            cmd.dispatch((extent.width + 7) / 8, (extent.height + 7) / 8, 1);
        }
    };
}
