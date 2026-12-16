#pragma once

#include "Domain/Type.h"
#include <vulkan/vulkan.hpp>
#include <algorithm>
#include <bit>
#include <cstring>
#include <span>
#include <stdexcept>
#include <type_traits>

namespace FlintEngine::Vulkan
{
    ui4 FindMemory(vk::PhysicalDevice gpu, vk::MemoryRequirements requirements, vk::MemoryPropertyFlags flags)
    {
        const auto _props = gpu.getMemoryProperties();
        for (ui4 i = 0; i < _props.memoryTypeCount; ++i)
        {
            if ((requirements.memoryTypeBits & (1u << i)) && (_props.memoryTypes[i].propertyFlags & flags) == flags)
            {
                return i;
            }
        }

        throw std::runtime_error("No compatible Vulkan memory type");
    }

    struct Buffer
    {
        vk::UniqueDeviceMemory m_memory;
        vk::UniqueBuffer m_buffer;

        Buffer(vk::PhysicalDevice gpu, vk::Device device, vk::DeviceSize bytes, vk::BufferUsageFlags usage,
               vk::MemoryPropertyFlags properties)
        {
            m_buffer = device.createBufferUnique({ {}, bytes, usage });
            const auto _req = device.getBufferMemoryRequirements(*m_buffer);
            const auto _type = FindMemory(gpu, _req, properties);
            m_memory = device.allocateMemoryUnique({ _req.size, _type });
            device.bindBufferMemory(*m_buffer, *m_memory, 0);
        }
    };

    // NOTE: Only written after the previous frame fence has signaled.
    struct UploadBuffer
    {
        vk::UniqueDeviceMemory m_memory;
        vk::UniqueBuffer m_buffer;
        vk::DeviceSize m_capacity = 0;
        void* m_mapped = nullptr;

        template <class T>
            requires std::is_trivially_copyable_v<T>
        void Upload(vk::PhysicalDevice gpu, vk::Device device, std::span<const T> data, vk::BufferUsageFlags usage)
        {
            if (data.size_bytes() > m_capacity)
            {
                auto _bytes = std::bit_ceil(std::max<size_t>(4096, data.size_bytes()));
                auto _next = device.createBufferUnique({ {}, _bytes, usage });
                auto _req = device.getBufferMemoryRequirements(*_next);

                const auto _type = FindMemory(
                    gpu, _req, vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
                auto _allocation = device.allocateMemoryUnique({ _req.size, _type });
                device.bindBufferMemory(*_next, *_allocation, 0);
                m_mapped = device.mapMemory(*_allocation, 0, _bytes);
                m_buffer = std::move(_next);
                m_memory = std::move(_allocation);
                m_capacity = _bytes;
            }

            std::memcpy(m_mapped, data.data(), data.size_bytes());
        }
    };
}
