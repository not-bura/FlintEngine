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
        vk::UniqueDeviceMemory memory;
        vk::UniqueBuffer buffer;

        Buffer(vk::PhysicalDevice gpu, vk::Device device, vk::DeviceSize bytes, vk::BufferUsageFlags usage,
               vk::MemoryPropertyFlags properties)
        {
            buffer = device.createBufferUnique({ {}, bytes, usage });
            const auto _req = device.getBufferMemoryRequirements(*buffer);
            const auto _type = FindMemory(gpu, _req, properties);
            memory = device.allocateMemoryUnique({ _req.size, _type });
            device.bindBufferMemory(*buffer, *memory, 0);
        }
    };

    // NOTE: Only written after the previous frame fence has signaled.
    struct UploadBuffer
    {
        vk::UniqueDeviceMemory memory;
        vk::UniqueBuffer buffer;
        vk::DeviceSize capacity = 0;
        void* mapped = nullptr;

        template <class T>
            requires std::is_trivially_copyable_v<T>
        void Upload(vk::PhysicalDevice gpu, vk::Device device, std::span<const T> data, vk::BufferUsageFlags usage)
        {
            if (data.size_bytes() > capacity)
            {
                auto _bytes = std::bit_ceil(std::max<size_t>(4096, data.size_bytes()));
                auto _next = device.createBufferUnique({ {}, _bytes, usage });
                auto _req = device.getBufferMemoryRequirements(*_next);

                const auto _type = FindMemory(
                    gpu, _req, vk::MemoryPropertyFlagBits::eHostVisible | vk::MemoryPropertyFlagBits::eHostCoherent);
                auto _allocation = device.allocateMemoryUnique({ _req.size, _type });
                device.bindBufferMemory(*_next, *_allocation, 0);
                mapped = device.mapMemory(*_allocation, 0, _bytes);
                buffer = std::move(_next);
                memory = std::move(_allocation);
                capacity = _bytes;
            }

            std::memcpy(mapped, data.data(), data.size_bytes());
        }
    };
}
