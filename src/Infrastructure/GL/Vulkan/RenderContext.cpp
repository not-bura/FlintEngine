#define NOMINMAX
#define VK_USE_PLATFORM_WIN32_KHR
#include <vulkan/vulkan.hpp>
#include "../Renderer2D.h"
#include "../RenderGraph.h"
#include "../DynamicGraph.h"
#include "../Renderer3D.h"
#include "../TraceScene.h"
#include "Instances.h"
#include "GraphCompute.h"
#ifdef _DEBUG
#include "FrameTimer.h"
#endif
#include <cmath>
#include <stdexcept>
#include "../RenderContext.h"
#include <span>
#include <cstring>
#include <bit>
#include <atomic>
#include <array>
#include <algorithm>
#include <unordered_map>
#include <filesystem>
#include <fstream>

namespace FlintEngine
{
    using Vulkan::Buffer;
    using Vulkan::FindMemory;
    using Vulkan::UploadBuffer;

    namespace
    {
        constexpr ui4 shadowCode[] =
#include "shadow.vert.inc"
            ;

        constexpr ui4 meshCode[] =
#include "mesh.vert.inc"
            ;

        constexpr ui4 meshFragment[] =
#include "mesh.frag.inc"
            ;

        constexpr ui4 opaqueFragment[] =
#include "opaque.frag.inc"
            ;

        constexpr ui4 geometryFragment[] =
#include "geometry.frag.inc"
            ;

        constexpr ui4 geometryTextureFragment[] =
#include "geometryTexture.frag.inc"
            ;

        constexpr ui4 lightingFragment[] =
#include "lighting.frag.inc"
            ;

        struct PipelineStore
        {
            static constexpr ui4 maxBytes = 64u << 20;
            std::filesystem::path m_path;

            static ui4 Checksum(std::span<const ui1> data)
            {
                ui4 _hash = 2166136261u;
                for (auto byte : data)
                {
                    _hash = (_hash ^ byte) * 16777619u;
                }
                return _hash;
            }

            std::vector<ui1> Load(const vk::PhysicalDeviceProperties& properties)
            {
                wchar_t _root[32768];
                const auto _size = GetEnvironmentVariableW(L"LOCALAPPDATA", _root, 32768);
                if (!_size || _size >= 32768)
                {
                    return {};
                }

                auto _key = std::to_wstring(properties.vendorID) + L"-" + std::to_wstring(properties.deviceID) + L"-" +
                            std::to_wstring(properties.driverVersion);
                for (auto byte : properties.pipelineCacheUUID)
                {
                    _key += L"-" + std::to_wstring(byte);
                }
                m_path = std::filesystem::path(_root) / L"FlintEngine" / (_key + L".vkcache");
                std::ifstream _file(m_path, std::ios::binary | std::ios::ate);
                const std::streamoff _length = _file.tellg();
                if (_length < static_cast<std::streamoff>(sizeof(VkPipelineCacheHeaderVersionOne) + sizeof(ui4)) ||
                    _length > maxBytes + sizeof(ui4))
                {
                    return {};
                }

                _file.seekg(0);
                ui4 _checksum{};
                std::vector<ui1> _data(size_t(_length) - sizeof(ui4));
                if (!_file.read(reinterpret_cast<char*>(&_checksum), sizeof(ui4)) ||
                    !_file.read(reinterpret_cast<char*>(_data.data()), _data.size()) || Checksum(_data) != _checksum)
                {
                    return {};
                }

                VkPipelineCacheHeaderVersionOne _header;
                std::memcpy(&_header, _data.data(), sizeof(_header));
                if (_header.headerSize != sizeof(_header) ||
                    _header.headerVersion != VK_PIPELINE_CACHE_HEADER_VERSION_ONE ||
                    _header.vendorID != properties.vendorID || _header.deviceID != properties.deviceID ||
                    std::memcmp(_header.pipelineCacheUUID, properties.pipelineCacheUUID.data(), VK_UUID_SIZE))
                {
                    return {};
                }
                return _data;
            }

            void Save(vk::Device device, vk::PipelineCache cache) const
            {
                size_t _size = 0;
                if (m_path.empty() || vkGetPipelineCacheData(device, cache, &_size, nullptr) != VK_SUCCESS || !_size ||
                    _size > maxBytes)
                {
                    return;
                }
                std::vector<ui1> _data(_size);
                if (vkGetPipelineCacheData(device, cache, &_size, _data.data()) != VK_SUCCESS)
                {
                    return;
                }

                _data.resize(_size);
                const auto _checksum = Checksum(_data);
                std::error_code _error;
                std::filesystem::create_directories(m_path.parent_path(), _error);
                auto _temp = m_path;
                _temp += L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
                std::ofstream _file(_temp, std::ios::binary);
                _file.write(reinterpret_cast<const char*>(&_checksum), sizeof(ui4));
                _file.write(reinterpret_cast<const char*>(_data.data()), _size);
                _file.close();
                if (!_file || !MoveFileExW(_temp.c_str(), m_path.c_str(), MOVEFILE_REPLACE_EXISTING))
                {
                    std::filesystem::remove(_temp, _error);
                }
            }
        };

        struct CameraConstants
        {
            Matrix4x4 m_modelView;
            float m_projection[4];
            Color01 m_tint{ 1.f, 1.f, 1.f, 1.f };
            float m_surface[4]{};
            ui4 m_instanceStart = 0;
        };

        static_assert(sizeof(CameraConstants) == 116 && offsetof(CameraConstants, m_instanceStart) == 112 &&
                      offsetof(CameraConstants, m_surface) == 96 && offsetof(CameraConstants, m_tint) == 80 &&
                      offsetof(CameraConstants, m_projection) == 64);
        static_assert(sizeof(Vertex3D) == 48 && offsetof(Vertex3D, m_normal) == 36 && offsetof(Vertex3D, m_u) == 28 && offsetof(Vertex3D, m_color) == 12);
        static_assert(std::is_trivially_copyable_v<Vertex3D> && std::is_standard_layout_v<Vertex3D>);

        enum class PipelineKind
        {
            Flat,
            Mask,
            Opaque,
            ForwardDepth,
            ForwardEqual,
            Transparent,
            Shadow,
            Geometry,
            Composite
        };

        constexpr auto gbufferFormat = vk::Format::eR8G8B8A8Unorm;
        constexpr auto sceneFormat = vk::Format::eR16G16B16A16Sfloat;

        vk::Format ColorFormat(TargetFormat format)
        {
            switch (format)
            {
            case TargetFormat::RGBA16Float:
                return sceneFormat;
            case TargetFormat::RGBA8Unorm:
                return vk::Format::eR8G8B8A8Unorm;
            case TargetFormat::R8Unorm:
                return vk::Format::eR8Unorm;
            case TargetFormat::R16Float:
                return vk::Format::eR16Sfloat;
            case TargetFormat::RG16Float:
                return vk::Format::eR16G16Sfloat;
            }
            throw std::invalid_argument("Unknown color target format");
        }

        constexpr auto readOnlyDepth = vk::ImageLayout::eDepthStencilReadOnlyOptimal;
        constexpr auto depthLayout = vk::ImageLayout::eDepthStencilAttachmentOptimal;
        constexpr vk::ImageSubresourceRange depthRange(vk::ImageAspectFlagBits::eDepth, 0, 1, 0, 1);

        constexpr ui4 vertexCode[] =
#include "flat.vert.inc"
            ;
        constexpr ui4 fragmentCode[] =
#include "flat.frag.inc"
            ;

        constexpr ui4 compositeVertex[] =
#include "composite.vert.inc"
            ;
        constexpr ui4 bloomFragment[] =
#include "bloom.frag.inc"
            ;
        constexpr ui4 compositeFragment[] =
#include "composite.frag.inc"
            ;

        static_assert(sizeof(Vertex2D) == 24 && offsetof(Vertex2D, m_color) == 8);
        static_assert(offsetof(MaskVertex, m_color) == offsetof(Vertex2D, m_color));
        static_assert(std::is_trivially_copyable_v<Vertex2D> && std::is_standard_layout_v<Vertex2D>);

        struct StaticMesh
        {
            vk::DeviceSize m_indexOffset;
            ui4 m_indexCount;
            Vulkan::Bounds m_bounds;
            Buffer m_storage;
            std::unique_ptr<Buffer> m_staging;

            StaticMesh(vk::PhysicalDevice gpu, vk::Device device, std::span<const Vertex3D> vertices,
                       std::span<const ui4> indices)
                : m_indexOffset(vertices.size_bytes())
                , m_indexCount(static_cast<ui4>(indices.size()))
                , m_bounds(vertices)
                , m_storage(gpu, device, vertices.size_bytes() + indices.size_bytes(),
                            vk::BufferUsageFlagBits::eTransferDst | vk::BufferUsageFlagBits::eVertexBuffer |
                                vk::BufferUsageFlagBits::eIndexBuffer,
                            vk::MemoryPropertyFlagBits::eDeviceLocal)
            {
                // NOTE: Both regions are four-byte aligned and share one transfer.
                const auto _bytes = vertices.size_bytes() + indices.size_bytes();
                m_staging = std::make_unique<Buffer>(gpu, device, _bytes, vk::BufferUsageFlagBits::eTransferSrc,
                                                     vk::MemoryPropertyFlagBits::eHostVisible |
                                                         vk::MemoryPropertyFlagBits::eHostCoherent);
                auto* _mapped = static_cast<ui1*>(device.mapMemory(*m_staging->m_memory, 0, _bytes));
                std::memcpy(_mapped, vertices.data(), vertices.size_bytes());
                std::memcpy(_mapped + m_indexOffset, indices.data(), indices.size_bytes());
                device.unmapMemory(*m_staging->m_memory);
            }

            void Upload(vk::CommandBuffer cmd)
            {
                const vk::BufferCopy _copy(0, 0, m_indexOffset + m_indexCount * sizeof(ui4));
                cmd.copyBuffer(*m_staging->m_buffer, *m_storage.m_buffer, _copy);
            }
        };

        constexpr auto vertex = vk::ShaderStageFlagBits::eVertex;
        constexpr auto output = vk::PipelineStageFlagBits::eColorAttachmentOutput;
        constexpr auto attachment = vk::ImageLayout::eColorAttachmentOptimal;
        constexpr auto present = vk::ImageLayout::ePresentSrcKHR;
        constexpr vk::ImageSubresourceRange range(vk::ImageAspectFlagBits::eColor, 0, 1, 0, 1);
    }

    namespace
    {
        constexpr auto sampled = vk::ImageLayout::eShaderReadOnlyOptimal;
        constexpr auto fragment = vk::ShaderStageFlagBits::eFragment;
        constexpr auto textureBinding = vk::DescriptorType::eCombinedImageSampler;

        struct Image2D
        {
            vk::UniqueDeviceMemory m_memory;
            vk::UniqueImage m_image;
            vk::UniqueImageView m_view;

            Image2D(vk::PhysicalDevice gpu, vk::Device device, vk::Extent2D extent, vk::Format format,
                    vk::ImageUsageFlags usage, vk::ImageSubresourceRange subresources,
                    vk::SampleCountFlagBits samples = vk::SampleCountFlagBits::e1)
            {
                m_image = device.createImageUnique({ {},
                                                     vk::ImageType::e2D,
                                                     format,
                                                     { extent.width, extent.height, 1 },
                                                     subresources.levelCount,
                                                     1,
                                                     samples,
                                                     vk::ImageTiling::eOptimal,
                                                     usage });

                const auto _req = device.getImageMemoryRequirements(*m_image);
                const auto _type = FindMemory(gpu, _req, vk::MemoryPropertyFlagBits::eDeviceLocal);
                m_memory = device.allocateMemoryUnique({ _req.size, _type });
                device.bindImageMemory(*m_image, *m_memory, 0);
                m_view =
                    device.createImageViewUnique({ {}, *m_image, vk::ImageViewType::e2D, format, {}, subresources });
            }
        };

        struct PathTracer
        {
            struct Parameters
            {
                float m_eye[4];
                float m_right[4];
                float m_up[4];
                float m_forward[4];
                float m_sphere[4];
                float m_lamp[4];
                ui4 m_sample;
                ui4 m_bounces;
                SphereMaterial m_material;
                float m_ior;

                bool operator==(const Parameters&) const = default;
            };
            static_assert(sizeof(Parameters) == 112 && offsetof(Parameters, m_sample) == 96);

            vk::UniqueDescriptorSetLayout m_setLayout;
            vk::UniqueDescriptorPool m_pool;
            vk::DescriptorSet m_set;
            vk::UniquePipelineLayout m_layout;
            vk::UniquePipeline m_compute;
            vk::UniquePipeline m_resolve;
            std::unique_ptr<Image2D> m_history;
            Parameters m_previous{};
            vk::Extent2D m_extent;
            ui4 m_samples = 0;

            void Warmup(vk::Device device, vk::PipelineCache cache)
            {
                constexpr auto _compute = vk::ShaderStageFlagBits::eCompute;
                constexpr auto _storage = vk::DescriptorType::eStorageImage;
                vk::DescriptorSetLayoutBinding _binding(0, _storage, 1, _compute | fragment);
                m_setLayout = device.createDescriptorSetLayoutUnique({ {}, 1, &_binding });
                vk::DescriptorPoolSize _size(_storage, 1);
                m_pool = device.createDescriptorPoolUnique({ {}, 1, 1, &_size });
                m_set = device.allocateDescriptorSets({ *m_pool, 1, &*m_setLayout }).front();

                vk::PushConstantRange _push(_compute, 0, sizeof(Parameters));
                m_layout = device.createPipelineLayoutUnique({ {}, 1, &*m_setLayout, 1, &_push });
                static constexpr ui4 _code[] =
#include "cornell.comp.inc"
                    ;
                auto _module = device.createShaderModuleUnique({ {}, sizeof(_code), _code });
                vk::PipelineShaderStageCreateInfo _stage({}, _compute, *_module, "main");
                m_compute = device.createComputePipelineUnique(cache, { {}, _stage, *m_layout }).value;
            }

            void Prepare(vk::PhysicalDevice gpu, vk::Device device, vk::Extent2D extent, const TraceScene* scene)
            {
                if (!scene)
                {
                    m_history.reset();
                    m_samples = 0;
                    return;
                }

                if (!m_history || m_extent != extent)
                {
                    m_history = std::make_unique<Image2D>(gpu, device, extent, vk::Format::eR32G32B32A32Sfloat,
                                                          vk::ImageUsageFlagBits::eStorage, range);
                    m_extent = extent;
                    m_samples = 0;
                    vk::DescriptorImageInfo _image({}, *m_history->m_view, vk::ImageLayout::eGeneral);
                    vk::WriteDescriptorSet _write(m_set, 0, 0, 1, vk::DescriptorType::eStorageImage, &_image);
                    device.updateDescriptorSets(_write, {});
                }

                const auto& _camera = scene->m_camera;
                const auto _view = _camera.View();
                const auto& _v = _view.m_values;
                const Parameters _next{ { _camera.m_x, _camera.m_y, _camera.m_z,
                                          std::tan(_camera.m_verticalFov * 0.5f) },
                                        { _v[0], _v[4], _v[8], scene->m_apertureRadius },
                                        { _v[1], _v[5], _v[9], scene->m_focusDistance },
                                        { _v[2], _v[6], _v[10], scene->m_power },
                                        { scene->m_sphereX, scene->m_radius - 1.f, scene->m_sphereZ, scene->m_radius },
                                        { 0.f, 0.98f, scene->m_lightSize * 0.5f, scene->m_lightSize * 0.34f },
                                        0,
                                        scene->m_bounces,
                                        scene->m_material,
                                        scene->m_ior };
                // NOTE: Exposure and grading are applied after accumulation.
                if (_next != m_previous || m_samples > scene->m_sampleLimit)
                {
                    m_previous = _next;
                    m_samples = 0;
                }
            }

            void Trace(vk::CommandBuffer cmd)
            {
                using Stage = vk::PipelineStageFlagBits;
                using Access = vk::AccessFlagBits;
                constexpr auto _general = vk::ImageLayout::eGeneral;
                constexpr auto _ignored = VK_QUEUE_FAMILY_IGNORED;
                vk::ImageMemoryBarrier _write({}, Access::eShaderWrite | Access::eShaderRead,
                                              m_samples ? _general : vk::ImageLayout::eUndefined, _general, _ignored,
                                              _ignored, *m_history->m_image, range);
                if (m_samples)
                {
                    _write.srcAccessMask = Access::eShaderWrite | Access::eShaderRead;
                }
                cmd.pipelineBarrier(Stage::eComputeShader | Stage::eFragmentShader, Stage::eComputeShader, {}, {}, {},
                                    _write);

                auto _params = m_previous;
                _params.m_sample = m_samples;
                cmd.bindPipeline(vk::PipelineBindPoint::eCompute, *m_compute);
                cmd.bindDescriptorSets(vk::PipelineBindPoint::eCompute, *m_layout, 0, m_set, {});
                cmd.pushConstants(*m_layout, vk::ShaderStageFlagBits::eCompute, 0, sizeof(_params), &_params);
                cmd.dispatch((m_extent.width + 7) / 8, (m_extent.height + 7) / 8, 1);

                vk::ImageMemoryBarrier _read(Access::eShaderWrite, Access::eShaderRead, _general, _general, _ignored,
                                             _ignored, *m_history->m_image, range);
                cmd.pipelineBarrier(Stage::eComputeShader, Stage::eFragmentShader, {}, {}, {}, _read);
            }

            void Resolve(vk::CommandBuffer cmd) const
            {
                cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, *m_resolve);
                cmd.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, *m_layout, 0, m_set, {});
                cmd.draw(3, 1, 0, 0);
            }
        };

        struct TextureBindings
        {
            vk::UniqueDescriptorSetLayout m_layout;
            vk::UniqueSampler m_nearest;
            vk::UniqueSampler m_linear;

            vk::UniqueSampler m_anisotropic;
            bool m_mipmaps = false;
            float m_maxAnisotropy = 1.f;

            TextureBindings(vk::PhysicalDevice gpu, vk::Device device)
            {
                vk::DescriptorSetLayoutBinding _binding(0, textureBinding, 1, fragment);
                m_layout = device.createDescriptorSetLayoutUnique({ {}, 1, &_binding });

                vk::SamplerCreateInfo _info;
                _info.addressModeU = _info.addressModeV = vk::SamplerAddressMode::eClampToEdge;
                constexpr auto _required = vk::FormatFeatureFlagBits::eBlitSrc | vk::FormatFeatureFlagBits::eBlitDst |
                                           vk::FormatFeatureFlagBits::eSampledImageFilterLinear;
                const auto _features = gpu.getFormatProperties(vk::Format::eR8G8B8A8Unorm).optimalTilingFeatures;
                m_mipmaps = (_features & _required) == _required;
                _info.maxLod = VK_LOD_CLAMP_NONE;
                m_nearest = device.createSamplerUnique(_info);
                _info.magFilter = _info.minFilter = vk::Filter::eLinear;
                _info.mipmapMode = vk::SamplerMipmapMode::eLinear;
                m_linear = device.createSamplerUnique(_info);
                if (gpu.getFeatures().samplerAnisotropy)
                {
                    m_maxAnisotropy = std::min(8.f, gpu.getProperties().limits.maxSamplerAnisotropy);
                    _info.anisotropyEnable = true;
                    _info.maxAnisotropy = m_maxAnisotropy;
                    m_anisotropic = device.createSamplerUnique(_info);
                }
            }
        };

        struct Texture
        {
            vk::Extent3D m_extent;
            vk::ImageSubresourceRange m_range;
            Image2D m_image;
            std::unique_ptr<Buffer> m_staging;
            vk::UniqueDescriptorPool m_pool;
            vk::DescriptorSet m_nearest;
            vk::DescriptorSet m_linear;
            vk::DescriptorSet m_anisotropic;

            Texture(vk::PhysicalDevice gpu, vk::Device device, const TextureBindings& bindings, ui4 width, ui4 height,
                    std::span<const Color32> pixels)
                : m_extent(width, height, 1)
                , m_range(vk::ImageAspectFlagBits::eColor, 0,
                          TextureFootprint(width, height, bindings.m_mipmaps).m_levels, 0, 1)
                , m_image(gpu, device, { width, height }, vk::Format::eR8G8B8A8Unorm,
                          vk::ImageUsageFlagBits::eTransferDst | vk::ImageUsageFlagBits::eSampled |
                              (m_range.levelCount > 1 ? vk::ImageUsageFlagBits::eTransferSrc : vk::ImageUsageFlags{}),
                          m_range)
            {
                const auto _bytes = pixels.size_bytes();
                m_staging = std::make_unique<Buffer>(gpu, device, _bytes, vk::BufferUsageFlagBits::eTransferSrc,
                                                     vk::MemoryPropertyFlagBits::eHostVisible |
                                                         vk::MemoryPropertyFlagBits::eHostCoherent);
                auto* _mapped = device.mapMemory(*m_staging->m_memory, 0, _bytes);
                std::memcpy(_mapped, pixels.data(), _bytes);
                device.unmapMemory(*m_staging->m_memory);

                // NOTE: Immutable sets let adjacent draws sample the same image with different filters.
                const ui4 _count = bindings.m_anisotropic ? 3u : 2u;
                vk::DescriptorPoolSize _size(textureBinding, _count);
                m_pool = device.createDescriptorPoolUnique({ {}, _count, 1, &_size });
                const vk::DescriptorSetLayout _layouts[]{ *bindings.m_layout, *bindings.m_layout, *bindings.m_layout };
                const auto _sets = device.allocateDescriptorSets({ *m_pool, _count, _layouts });
                m_nearest = _sets[0];
                m_linear = _sets[1];
                m_anisotropic = bindings.m_anisotropic ? _sets[2] : m_linear;
                const vk::Sampler _samplers[]{ *bindings.m_nearest, *bindings.m_linear, bindings.m_anisotropic.get() };
                vk::DescriptorImageInfo _images[3];
                vk::WriteDescriptorSet _writes[3];
                for (ui4 i = 0; i < _count; ++i)
                {
                    _images[i] = vk::DescriptorImageInfo(_samplers[i], *m_image.m_view, sampled);
                    _writes[i] = vk::WriteDescriptorSet(_sets[i], 0, 0, 1, textureBinding, &_images[i]);
                }
                device.updateDescriptorSets(vk::ArrayProxy<const vk::WriteDescriptorSet>(_count, _writes), {});
            }

            void Upload(vk::CommandBuffer cmd) const
            {
                constexpr auto _transfer = vk::ImageLayout::eTransferDstOptimal;
                const vk::ImageMemoryBarrier _begin({}, vk::AccessFlagBits::eTransferWrite, vk::ImageLayout::eUndefined,
                                                    _transfer, VK_QUEUE_FAMILY_IGNORED, VK_QUEUE_FAMILY_IGNORED,
                                                    *m_image.m_image, m_range);
                cmd.pipelineBarrier(vk::PipelineStageFlagBits::eTopOfPipe, vk::PipelineStageFlagBits::eTransfer, {}, {},
                                    {}, _begin);

                const vk::BufferImageCopy _region(0, 0, 0, { vk::ImageAspectFlagBits::eColor, 0, 0, 1 }, {}, m_extent);
                cmd.copyBufferToImage(*m_staging->m_buffer, *m_image.m_image, _transfer, _region);

                // NOTE: Generate lower levels on the GPU. Only level zero crosses the upload buffer.
                using Stage = vk::PipelineStageFlagBits;
                using Access = vk::AccessFlagBits;
                constexpr auto _source = vk::ImageLayout::eTransferSrcOptimal;
                constexpr auto _ignored = VK_QUEUE_FAMILY_IGNORED;
                auto _level = range;
                vk::Offset3D _size(si4(m_extent.width), si4(m_extent.height), 1);
                for (ui4 i = 1; i < m_range.levelCount; ++i)
                {
                    _level.baseMipLevel = i - 1;
                    vk::ImageMemoryBarrier _read(Access::eTransferWrite, Access::eTransferRead, _transfer, _source,
                                                 _ignored, _ignored, *m_image.m_image, _level);
                    cmd.pipelineBarrier(Stage::eTransfer, Stage::eTransfer, {}, {}, {}, _read);

                    const vk::Offset3D _next(std::max(1, _size.x / 2), std::max(1, _size.y / 2), 1);
                    vk::ImageBlit _blit;
                    _blit.srcSubresource = vk::ImageSubresourceLayers(vk::ImageAspectFlagBits::eColor, i - 1, 0, 1);
                    _blit.dstSubresource = vk::ImageSubresourceLayers(vk::ImageAspectFlagBits::eColor, i, 0, 1);
                    _blit.srcOffsets[1] = _size;
                    _blit.dstOffsets[1] = _next;
                    cmd.blitImage(*m_image.m_image, _source, *m_image.m_image, _transfer, _blit, vk::Filter::eLinear);
                    _size = _next;
                }

                _level.baseMipLevel = m_range.levelCount - 1;
                vk::ImageMemoryBarrier _ready[2];
                _ready[0] = vk::ImageMemoryBarrier(Access::eTransferWrite, Access::eShaderRead, _transfer, sampled,
                                                   _ignored, _ignored, *m_image.m_image, _level);
                if (m_range.levelCount > 1)
                {
                    _level.baseMipLevel = 0;
                    _level.levelCount = m_range.levelCount - 1;
                    _ready[1] =
                        vk::ImageMemoryBarrier(Access::eTransferRead | Access::eTransferWrite, Access::eShaderRead,
                                               _source, sampled, _ignored, _ignored, *m_image.m_image, _level);
                }
                cmd.pipelineBarrier(
                    Stage::eTransfer, Stage::eFragmentShader, {}, {}, {},
                    vk::ArrayProxy<const vk::ImageMemoryBarrier>(m_range.levelCount > 1 ? 2u : 1u, _ready));
            }
        };

        struct LightData
        {
            Lighting m_lights;
            ui4 m_resolution;
            ui4 m_debugView;
            float m_far;
            float m_projection[4];
            float m_studio[4];
        };

        static_assert(sizeof(PointLight) == 32 && offsetof(Lighting, m_count) == 288 &&
                      offsetof(LightData, m_resolution) == 292 && offsetof(LightData, m_debugView) == 296 &&
                      offsetof(LightData, m_projection) == 304 && offsetof(LightData, m_studio) == 320);

        struct LightBindings
        {
            UploadBuffer m_buffer;
            std::unique_ptr<Image2D> m_shadow;
            bool m_pendingFallback = false;
            vk::Extent2D m_extent;
            vk::UniqueDescriptorSetLayout m_layout;
            vk::UniqueDescriptorPool m_pool;
            vk::DescriptorSet m_set;
            vk::UniquePipeline m_pipeline;

            explicit LightBindings(vk::Device device)
            {
                constexpr auto _uniform = vk::DescriptorType::eUniformBuffer;
                vk::DescriptorSetLayoutBinding _bindings[]{ { 0, _uniform, 1,
                                                              vertex | fragment | vk::ShaderStageFlagBits::eCompute },
                                                            { 1, textureBinding, 1, fragment } };
                m_layout = device.createDescriptorSetLayoutUnique({ {}, 2, _bindings });
                vk::DescriptorPoolSize _sizes[]{ { _uniform, 1 }, { textureBinding, 1 } };
                m_pool = device.createDescriptorPoolUnique({ {}, 1, 2, _sizes });
                m_set = device.allocateDescriptorSets({ *m_pool, 1, &*m_layout }).front();
            }

            void Update(vk::PhysicalDevice gpu, vk::Device device, vk::Format format, vk::Sampler sampler,
                        const LightData& data)
            {
                m_buffer.Upload(gpu, device, std::span<const LightData>(&data, 1),
                                vk::BufferUsageFlagBits::eUniformBuffer);
                // NOTE: Disabled shadows still require a valid sampler binding.
                const ui4 _size = std::max(1u, data.m_resolution);
                if (m_shadow && m_extent.width == _size)
                {
                    return;
                }

                const vk::Extent2D _extent(_size, _size);
                m_shadow = std::make_unique<Image2D>(
                    gpu, device, _extent, format,
                    vk::ImageUsageFlagBits::eDepthStencilAttachment | vk::ImageUsageFlagBits::eSampled, depthRange);
                m_extent = _extent;
                m_pendingFallback = !data.m_resolution;
                vk::DescriptorBufferInfo _info(*m_buffer.m_buffer, 0, sizeof(LightData));
                vk::DescriptorImageInfo _image(sampler, *m_shadow->m_view, sampled);
                const vk::WriteDescriptorSet _writes[]{ { m_set, 0, 0, 1, vk::DescriptorType::eUniformBuffer, nullptr,
                                                          &_info },
                                                        { m_set, 1, 0, 1, textureBinding, &_image } };
                device.updateDescriptorSets(_writes, {});
            }
        };

        struct FullscreenPass
        {
            struct Parameters
            {
                float m_brightness;
                float m_contrast;
                float m_saturation;
                float m_exposure;
                float m_bloomStrength;
                ToneMapping m_toneMapping;
                ui4 m_encodeSRGB;
            };

            vk::UniqueSampler m_nearest;
            vk::UniqueSampler m_linear;
            vk::UniqueDescriptorSetLayout m_setLayout;
            vk::UniqueDescriptorPool m_pool;
            vk::DescriptorSet m_set;
            vk::UniquePipelineLayout m_layout;
            vk::UniquePipeline m_pipeline;

            explicit FullscreenPass(vk::Device device, ui4 inputs, vk::DescriptorSetLayout lights = {})
            {
                vk::SamplerCreateInfo _sampler;
                _sampler.addressModeU = _sampler.addressModeV = vk::SamplerAddressMode::eClampToEdge;
                m_nearest = device.createSamplerUnique(_sampler);
                _sampler.minFilter = _sampler.magFilter = vk::Filter::eLinear;
                m_linear = device.createSamplerUnique(_sampler);

                vk::DescriptorSetLayoutBinding _bindings[]{ { 0, textureBinding, 1, fragment },
                                                            { 1, textureBinding, 1, fragment },
                                                            { 2, textureBinding, 1, fragment } };
                m_setLayout = device.createDescriptorSetLayoutUnique({ {}, inputs, _bindings });
                vk::DescriptorPoolSize _size(textureBinding, inputs);
                m_pool = device.createDescriptorPoolUnique({ {}, 1, 1, &_size });
                m_set = device.allocateDescriptorSets({ *m_pool, 1, &*m_setLayout }).front();

                vk::PushConstantRange _settings(fragment, 0, sizeof(Parameters));
                const vk::DescriptorSetLayout _layouts[]{ *m_setLayout, lights };
                m_layout =
                    device.createPipelineLayoutUnique({ {}, lights ? 2u : 1u, _layouts, lights ? 0u : 1u, &_settings });
            }

            void SetSource(vk::Device device, vk::ImageView view, ScaleFilter filter, ui4 binding = 0)
            {
                const auto _sampler = filter == ScaleFilter::Linear ? *m_linear : *m_nearest;
                vk::DescriptorImageInfo _image(_sampler, view, sampled);
                vk::WriteDescriptorSet _write(m_set, binding, 0, 1, textureBinding, &_image);
                device.updateDescriptorSets(_write, {});
            }

            void Draw(vk::CommandBuffer cmd, CompositeEffect effect, const GraphicsSettings& settings,
                      bool encode = false) const
            {
                const Parameters _params{ settings.m_brightness,
                                          settings.m_contrast,
                                          effect == CompositeEffect::Grayscale ? 0.f : settings.m_saturation,
                                          std::exp2(settings.m_exposureEV),
                                          settings.m_bloomStrength,
                                          settings.m_toneMapping,
                                          ui4(encode) };
                cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, *m_pipeline);
                cmd.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, *m_layout, 0, m_set, {});
                cmd.pushConstants(*m_layout, fragment, 0, sizeof(_params), &_params);
                cmd.draw(3, 1, 0, 0);
            }
        };
    }

    struct VulkanDevice
    {
        HWND m_window;
        vk::UniqueInstance m_instance;
        vk::UniqueSurfaceKHR m_surface;
        vk::PhysicalDevice m_gpu;
        vk::UniqueDevice m_device;
        vk::Queue m_queue;
        ui4 m_family = 0;

        explicit VulkanDevice(HWND hwnd)
            : m_window(hwnd)
        {
            vk::ApplicationInfo _app("FlintEngine", 1, nullptr, 0, VK_API_VERSION_1_3);
            const char* _extensions[] = { VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_WIN32_SURFACE_EXTENSION_NAME };
            m_instance = vk::createInstanceUnique({ {}, &_app, 0, nullptr, 2, _extensions });
            m_surface = m_instance->createWin32SurfaceKHRUnique({ {}, GetModuleHandle(nullptr), m_window });

            for (auto candidate : m_instance->enumeratePhysicalDevices())
            {
                if (candidate.getProperties().apiVersion < VK_API_VERSION_1_3)
                {
                    continue;
                }

                auto _features =
                    candidate.getFeatures2<vk::PhysicalDeviceFeatures2, vk::PhysicalDeviceVulkan13Features>();
                if (!_features.get<vk::PhysicalDeviceVulkan13Features>().dynamicRendering)
                {
                    continue;
                }

                auto _families = candidate.getQueueFamilyProperties();
                for (ui4 i = 0; i < _families.size(); ++i)
                {
                    constexpr auto _required = vk::QueueFlagBits::eGraphics | vk::QueueFlagBits::eCompute;
                    if ((_families[i].queueFlags & _required) != _required ||
                        !candidate.getSurfaceSupportKHR(i, *m_surface))
                    {
                        continue;
                    }

                    m_gpu = candidate;
                    float _priority = 1;
                    vk::DeviceQueueCreateInfo _q({}, i, 1, &_priority);
                    const char* _swap = VK_KHR_SWAPCHAIN_EXTENSION_NAME;
                    vk::PhysicalDeviceVulkan13Features _enabled;
                    _enabled.dynamicRendering = true;
                    vk::DeviceCreateInfo _info({}, 1, &_q, 0, nullptr, 1, &_swap);
                    vk::PhysicalDeviceFeatures _core;
                    _core.samplerAnisotropy = _features.get<vk::PhysicalDeviceFeatures2>().features.samplerAnisotropy;
                    _info.pEnabledFeatures = &_core;
                    _info.pNext = &_enabled;
                    m_device = m_gpu.createDeviceUnique(_info);
                    m_queue = m_device->getQueue(i, 0);
                    m_family = i;
                    return;
                }
            }
            throw std::runtime_error("Vulkan 1.3 with dynamic rendering and presentation is required.");
        }
    };

    struct RenderContext::State : VulkanDevice
    {
        TextureBindings m_bindings;
        LightBindings m_lights;
        Vulkan::InstancePipeline m_instancing;
        std::unordered_map<InstanceHandle, std::unique_ptr<Vulkan::InstanceData>> m_instances;
        std::unordered_map<TextureHandle, std::unique_ptr<Texture>> m_textures;
        std::unordered_map<MeshHandle, std::unique_ptr<StaticMesh>> m_meshes;

        struct FrameCommands
        {
            struct Geometry
            {
                UploadBuffer m_vertices;
                UploadBuffer m_indices;
            };

            RendererLists m_lists;
            std::vector<Geometry> m_geometry;
            std::vector<StaticMesh*> m_resolved;
            std::vector<Vulkan::InstanceData*> m_instances;
            std::vector<std::unique_ptr<Vulkan::InstanceData>> m_retiredInstances;
            std::vector<Texture*> m_textures;
            std::vector<std::unique_ptr<Texture>> m_retiredTextures;
            std::vector<std::unique_ptr<Buffer>> m_transfers;
            std::vector<std::unique_ptr<StaticMesh>> m_retired;
            vk::UniqueCommandPool m_pool;
            vk::CommandBuffer m_cmd;
        } m_commands;
        vk::UniquePipelineLayout m_layout;
        vk::UniquePipeline m_overlay;
        vk::UniquePipelineLayout m_maskLayout;
        vk::UniquePipeline m_maskPipeline;
        vk::UniquePipelineLayout m_meshLayout;
        struct SurfacePipelines
        {
            vk::UniquePipeline m_solid;
            vk::UniquePipeline m_textured;

            vk::Pipeline Select(const Material& material) const
            {
                return material.m_texture == TextureHandle::None ? *m_solid : *m_textured;
            }
        };

        struct ScenePipelines
        {
            SurfacePipelines m_forward;
            SurfacePipelines m_equal;
            vk::UniquePipeline m_depthOnly;
            SurfacePipelines m_transparent;
            vk::UniquePipeline m_flat;
            vk::UniquePipeline m_flatWithDepth;
        };

        // NOTE: Index by log2(samples) so toggling quality reuses compiled pipelines.
        std::array<ScenePipelines, 4> m_variants;
        std::unique_ptr<Image2D> m_multisample;
        vk::SampleCountFlagBits m_samples = vk::SampleCountFlagBits::e1;
        std::unique_ptr<Image2D> m_depth;
        vk::Format m_depthFormat = vk::Format::eUndefined;
        GraphicsSettings m_settings;
        DisplayInfo m_display;
        vk::Extent2D m_sceneExtent;
        vk::Extent2D m_maxSceneExtent;
        vk::Format m_outputFormat = vk::Format::eUndefined;
        ScaleFilter m_boundFilter = ScaleFilter::Linear;
        PipelineStore m_store;
        vk::UniquePipelineCache m_cache;
        std::unique_ptr<Image2D> m_scene;
        std::unique_ptr<Image2D> m_scratch;
        std::unique_ptr<FullscreenPass> m_postInputs[2];
        vk::UniquePipelineLayout m_postLayout;
        Vulkan::GraphCompute m_compute;
        bool m_storageScratch = false;
        struct PostPipeline
        {
            TargetFormat m_format;
            bool m_compute;
            vk::UniquePipeline m_pipeline;
        };

        std::unordered_map<PostShader, PostPipeline> m_postShaders;
        struct GraphSlot
        {
            vk::Extent2D m_extent;
            TargetFormat m_format = TargetFormat::RGBA16Float;
            std::unique_ptr<Image2D> m_target;
            std::unique_ptr<FullscreenPass> m_inputs;
            Vulkan::GraphCompute::Bindings m_bindings;
            bool m_compute = false;
        };

        std::vector<GraphSlot> m_graphSlots;
        bool m_useScratch = false;
        PathTracer m_tracer;
        FullscreenPass m_composite;
        FullscreenPass m_horizontal;
        FullscreenPass m_vertical;
        vk::Extent2D m_bloomExtent;
        std::unique_ptr<Image2D> m_bright;
        std::unique_ptr<Image2D> m_glow;
        FullscreenPass m_lighting;
        std::array<std::unique_ptr<Image2D>, 2> m_gbuffer;
        SurfacePipelines m_deferred;

        struct Swapchain
        {
            vk::UniqueSwapchainKHR m_chain;
            std::vector<vk::Image> m_images;
            std::vector<vk::UniqueImageView> m_views;
            std::vector<vk::UniqueSemaphore> m_ready;
            vk::Extent2D m_extent;
            ui4 m_index = 0;
            bool m_dirty = true;
        } m_swapchain;
        vk::UniqueSemaphore m_acquired;
        vk::UniqueFence m_finished;
#ifdef _DEBUG
        Vulkan::FrameTimer m_timer;
#endif

        explicit State(HWND hwnd)
            : VulkanDevice(hwnd)
            , m_bindings(m_gpu, *m_device)
            , m_lights(*m_device)
            , m_composite(*m_device, 2)
            , m_horizontal(*m_device, 1)
            , m_vertical(*m_device, 1)
            , m_lighting(*m_device, 3, *m_lights.m_layout)
        {
            const auto _data = m_store.Load(m_gpu.getProperties());
            if (!_data.empty())
            {
                try
                {
                    m_cache = m_device->createPipelineCacheUnique({ {}, _data.size(), _data.data() });
#ifdef _DEBUG
                    m_display.m_cacheBytes = ui4(_data.size());
#endif
                }
                catch (const vk::SystemError&)
                {
                    // NOTE: A rejected driver cache must not prevent startup.
                }
            }
            if (!m_cache)
            {
                m_cache = m_device->createPipelineCacheUnique(vk::PipelineCacheCreateInfo{});
            }
            const auto _limits = m_gpu.getProperties().limits;
            m_display.m_mipmaps = m_bindings.m_mipmaps;
            m_display.m_maxAnisotropy = m_bindings.m_maxAnisotropy;
            QuerySampleCounts(_limits);
            m_maxSceneExtent.width = std::min(
                { _limits.maxImageDimension2D, _limits.maxFramebufferWidth, _limits.maxViewportDimensions[0] });
            m_maxSceneExtent.height = std::min(
                { _limits.maxImageDimension2D, _limits.maxFramebufferHeight, _limits.maxViewportDimensions[1] });

            m_commands.m_pool = m_device->createCommandPoolUnique({ {}, m_family });
            m_commands.m_cmd =
                m_device->allocateCommandBuffers({ *m_commands.m_pool, vk::CommandBufferLevel::ePrimary, 1 }).front();
            vk::PushConstantRange _constants(vertex, 0, sizeof(Point2D));
            m_layout = m_device->createPipelineLayoutUnique({ {}, 0, nullptr, 1, &_constants });
            m_maskLayout = m_device->createPipelineLayoutUnique({ {}, 1, &*m_bindings.m_layout, 1, &_constants });
            m_acquired = m_device->createSemaphoreUnique({});
            m_finished = m_device->createFenceUnique({ vk::FenceCreateFlagBits::eSignaled });
#ifdef _DEBUG
            m_timer.Initialize(m_gpu, *m_device, m_family);
#endif
            Warmup();
        }

        ~State()
        {
            vkDeviceWaitIdle(*m_device);
        }

        void QuerySampleCounts(const vk::PhysicalDeviceLimits& limits)
        {
            using Feature = vk::FormatFeatureFlagBits;
            constexpr auto _hdr = Feature::eColorAttachment | Feature::eColorAttachmentBlend | Feature::eSampledImage |
                                  Feature::eSampledImageFilterLinear;
            if ((m_gpu.getFormatProperties(sceneFormat).optimalTilingFeatures & _hdr) != _hdr)
            {
                throw std::runtime_error("RGBA16F scene rendering requires blending and linear filtering");
            }

            const auto _color =
                m_gpu.getImageFormatProperties(sceneFormat, vk::ImageType::e2D, vk::ImageTiling::eOptimal,
                                               vk::ImageUsageFlagBits::eColorAttachment, {});
            auto _supported = _color.sampleCounts & limits.framebufferColorSampleCounts;

            for (auto format : { vk::Format::eD32Sfloat, vk::Format::eD16Unorm })
            {
                const auto _required =
                    vk::FormatFeatureFlagBits::eDepthStencilAttachment | vk::FormatFeatureFlagBits::eSampledImage;
                if ((m_gpu.getFormatProperties(format).optimalTilingFeatures & _required) == _required)
                {
                    m_depthFormat = format;
                    const auto _depth =
                        m_gpu.getImageFormatProperties(format, vk::ImageType::e2D, vk::ImageTiling::eOptimal,
                                                       vk::ImageUsageFlagBits::eDepthStencilAttachment, {});
                    _supported &= _depth.sampleCounts & limits.framebufferDepthSampleCounts;
                    break;
                }
            }

            m_display.m_supportedSampleMask = static_cast<ui4>(_supported) & 0xfu;
        }

        SurfacePipelines CreateSurfacePipelines(PipelineKind kind, vk::SampleCountFlagBits samples)
        {
            using Code = std::span<const ui4>;
            const bool _geometry = kind == PipelineKind::Geometry;
            const Code _solid = _geometry ? Code(geometryFragment) : Code(opaqueFragment);
            const Code _textured = _geometry ? Code(geometryTextureFragment) : Code(meshFragment);

            SurfacePipelines _result;
            _result.m_solid =
                CreatePipeline(sceneFormat, *m_meshLayout, meshCode, _solid, kind, samples, m_depthFormat);
            _result.m_textured =
                CreatePipeline(sceneFormat, *m_meshLayout, meshCode, _textured, kind, samples, m_depthFormat);
            return _result;
        }

        void Warmup()
        {
            static constexpr ui4 _resolve[] =
#include "resolve.frag.inc"
                ;
            m_tracer.Warmup(*m_device, *m_cache);
#ifdef _DEBUG
            ++m_display.m_pipelineCount;
#endif
            m_tracer.m_resolve =
                CreatePipeline(sceneFormat, *m_tracer.m_layout, compositeVertex, _resolve, PipelineKind::Composite);
            m_horizontal.m_pipeline = CreatePipeline(sceneFormat, *m_horizontal.m_layout, compositeVertex,
                                                     bloomFragment, PipelineKind::Composite);
            const bool _depth = m_depthFormat != vk::Format::eUndefined;
            if (_depth)
            {
                m_instancing.Warmup(m_gpu, *m_device, *m_lights.m_layout, *m_cache);
#ifdef _DEBUG
                ++m_display.m_pipelineCount;
#endif
                vk::PushConstantRange _constants(vertex, 0, sizeof(CameraConstants));
                const vk::DescriptorSetLayout _layouts[]{ *m_bindings.m_layout, *m_lights.m_layout,
                                                          *m_instancing.m_layout };
                m_meshLayout = m_device->createPipelineLayoutUnique({ {}, 3, _layouts, 1, &_constants });
                m_lights.m_pipeline = CreatePipeline(sceneFormat, *m_meshLayout, shadowCode, {}, PipelineKind::Shadow,
                                                     vk::SampleCountFlagBits::e1, m_depthFormat);
                m_deferred = CreateSurfacePipelines(PipelineKind::Geometry, vk::SampleCountFlagBits::e1);
                m_lighting.m_pipeline =
                    CreatePipeline(sceneFormat, *m_lighting.m_layout, compositeVertex, lightingFragment,
                                   PipelineKind::Composite, vk::SampleCountFlagBits::e1, m_depthFormat);
            }

            for (ui4 count = 1; count <= 8; count *= 2)
            {
                if (!(m_display.m_supportedSampleMask & count))
                {
                    continue;
                }

                auto& _variant = m_variants[std::countr_zero(count)];
                const auto _samples = static_cast<vk::SampleCountFlagBits>(count);
                _variant.m_flat =
                    CreatePipeline(sceneFormat, *m_layout, vertexCode, fragmentCode, PipelineKind::Flat, _samples);
                if (_depth)
                {
                    _variant.m_flatWithDepth = CreatePipeline(sceneFormat, *m_layout, vertexCode, fragmentCode,
                                                              PipelineKind::Flat, _samples, m_depthFormat);
                    _variant.m_forward = CreateSurfacePipelines(PipelineKind::Opaque, _samples);
                    _variant.m_equal = CreateSurfacePipelines(PipelineKind::ForwardEqual, _samples);
                    _variant.m_depthOnly = CreatePipeline(sceneFormat, *m_meshLayout, meshCode, {},
                                                          PipelineKind::ForwardDepth, _samples, m_depthFormat);
                    _variant.m_transparent = CreateSurfacePipelines(PipelineKind::Transparent, _samples);
                }
            }
        }

        void PrepareGeometry(bool deferred)
        {
            if (!m_meshLayout)
            {
                throw std::runtime_error("No supported depth format");
            }

            if (!m_depth)
            {
                m_depth = std::make_unique<Image2D>(m_gpu, *m_device, m_sceneExtent, m_depthFormat,
                                                    vk::ImageUsageFlagBits::eDepthStencilAttachment |
                                                        (m_samples == vk::SampleCountFlagBits::e1
                                                             ? vk::ImageUsageFlagBits::eSampled
                                                             : vk::ImageUsageFlags{}),
                                                    depthRange, m_samples);
            }

            if (deferred && !m_gbuffer[1])
            {
                vk::DescriptorImageInfo _images[3];
                vk::WriteDescriptorSet _writes[3];
                for (ui4 i = 0; i < 2; ++i)
                {
                    m_gbuffer[i] = std::make_unique<Image2D>(
                        m_gpu, *m_device, m_sceneExtent, gbufferFormat,
                        vk::ImageUsageFlagBits::eColorAttachment | vk::ImageUsageFlagBits::eSampled, range);
                    _images[i] = vk::DescriptorImageInfo(*m_lighting.m_nearest, *m_gbuffer[i]->m_view, sampled);
                    _writes[i] = vk::WriteDescriptorSet(m_lighting.m_set, i, 0, 1, textureBinding, &_images[i]);
                }
                _images[2] = vk::DescriptorImageInfo(*m_lighting.m_nearest, *m_depth->m_view, readOnlyDepth);
                _writes[2] = vk::WriteDescriptorSet(m_lighting.m_set, 2, 0, 1, textureBinding, &_images[2]);
                m_device->updateDescriptorSets(_writes, {});
            }
        }

        void Transition(const RenderGraph::Node& step)
        {
            using namespace RenderGraph;
            using Stage = vk::PipelineStageFlagBits;
            using Access = vk::AccessFlagBits;
            vk::ImageMemoryBarrier _barriers[9];
            ui4 _count = 0;
            vk::PipelineStageFlags _src;
            vk::PipelineStageFlags _dst;

            for (ui4 bits = step.m_reads | step.m_writes; bits; bits &= bits - 1)
            {
                const auto _id = static_cast<Image>(bits & (0u - bits));
                auto& _barrier = _barriers[_count++];
                _barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
                _barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
                _barrier.subresourceRange = range;
                switch (_id)
                {
                case Bright:
                    _barrier.image = *m_bright->m_image;
                    break;
                case Glow:
                    _barrier.image = *m_glow->m_image;
                    break;
                case SceneColor:
                    _barrier.image = *m_scene->m_image;
                    break;
                case Multisample:
                    _barrier.image = *m_multisample->m_image;
                    break;
                case Shadow:
                    _barrier.image = *m_lights.m_shadow->m_image;
                    _barrier.subresourceRange = depthRange;
                    break;
                case Depth:
                    _barrier.image = *m_depth->m_image;
                    _barrier.subresourceRange = depthRange;
                    break;
                case Albedo:
                case Normal:
                    _barrier.image = *m_gbuffer[_id == Normal]->m_image;
                    break;
                case BackBuffer:
                    _barrier.image = m_swapchain.m_images[m_swapchain.m_index];
                    break;
                }

                if (step.m_reads & _id)
                {
                    const bool _depth = _id == Depth || _id == Shadow;
                    _src |= _depth ? Stage::eEarlyFragmentTests | Stage::eLateFragmentTests
                                   : vk::PipelineStageFlags(output);
                    _barrier.oldLayout = _depth ? depthLayout : attachment;
                    _barrier.srcAccessMask =
                        _depth ? Access::eDepthStencilAttachmentWrite : Access::eColorAttachmentWrite;
                    if (_id == BackBuffer)
                    {
                        _dst |= Stage::eBottomOfPipe;
                        _barrier.newLayout = present;
                    }
                    else
                    {
                        _dst |= Stage::eFragmentShader;
                        if (_id == SceneColor)
                        {
                            _dst |= Stage::eComputeShader;
                        }
                        _barrier.newLayout = sampled;
                        _barrier.dstAccessMask = Access::eShaderRead;
                        if (_id == Depth)
                        {
                            // NOTE: Lighting samples depth and transparent surfaces test it without modifying it.
                            _dst |= Stage::eEarlyFragmentTests | Stage::eLateFragmentTests;
                            _barrier.newLayout = readOnlyDepth;
                            _barrier.dstAccessMask |= Access::eDepthStencilAttachmentRead;
                        }
                    }
                }
                else if (_id == Depth || _id == Shadow)
                {
                    _src |= Stage::eTopOfPipe;
                    _dst |= Stage::eEarlyFragmentTests | Stage::eLateFragmentTests;
                    _barrier.newLayout = depthLayout;
                    _barrier.dstAccessMask = Access::eDepthStencilAttachmentRead | Access::eDepthStencilAttachmentWrite;
                }
                else
                {
                    // NOTE: Match the acquire semaphore wait stage before discarding the swapchain image.
                    _src |= _id == BackBuffer ? output : Stage::eTopOfPipe;
                    _dst |= output;
                    _barrier.newLayout = attachment;
                    _barrier.dstAccessMask = Access::eColorAttachmentWrite;
                }
            }

            if (_count)
            {
                m_commands.m_cmd.pipelineBarrier(_src, _dst, {}, {}, {},
                                                 vk::ArrayProxy<const vk::ImageMemoryBarrier>(_count, _barriers));
            }
        }

        void BeginShadow()
        {
            SetViewport(m_lights.m_extent);
            vk::RenderingAttachmentInfo _depth;
            _depth.imageView = *m_lights.m_shadow->m_view;
            _depth.imageLayout = depthLayout;
            _depth.loadOp = vk::AttachmentLoadOp::eClear;
            _depth.storeOp = vk::AttachmentStoreOp::eStore;
            _depth.clearValue.depthStencil = vk::ClearDepthStencilValue(1.f, 0);
            m_commands.m_cmd.beginRendering({ {}, { { 0, 0 }, m_lights.m_extent }, 1, 0, 0, nullptr, &_depth });
        }

        void PrepareGraph(std::span<const RenderGraph::DynamicGraph::Step> steps)
        {
            // NOTE: The previous frame fence protects both descriptor updates and target replacement.
            m_graphSlots.resize(steps.size());
            for (size_t i = 0; i < steps.size(); ++i)
            {
                auto& _slot = m_graphSlots[i];
                const auto& _step = steps[i];
                const auto _size = _step.m_size.Resolve(m_sceneExtent.width, m_sceneExtent.height);
                const vk::Extent2D _extent(_size.m_width, _size.m_height);
                if (_extent.width > m_maxSceneExtent.width || _extent.height > m_maxSceneExtent.height)
                {
                    throw std::invalid_argument("Render target exceeds device limits");
                }
                const bool _compute = m_postShaders.at(_step.m_pass.m_shader).m_compute;
                if (!_compute && !_slot.m_inputs)
                {
                    _slot.m_inputs = std::make_unique<FullscreenPass>(*m_device, 3);
                }

                // NOTE: The final graph writer feeds the existing post chain through its first scratch image.
                if (i + 1 == steps.size() || _step.m_owner != i)
                {
                    _slot.m_target.reset();
                }
                else if (!_slot.m_target || _slot.m_extent != _extent || _slot.m_format != _step.m_format ||
                         _slot.m_compute != _compute)
                {
                    const auto _usage = vk::ImageUsageFlagBits::eSampled |
                                        (_compute ? vk::ImageUsageFlagBits::eStorage : vk::ImageUsageFlagBits::eColorAttachment);
                    _slot.m_target = std::make_unique<Image2D>(m_gpu, *m_device, _extent, ColorFormat(_step.m_format),
                                                               _usage, range);
                    _slot.m_format = _step.m_format;
                }
                _slot.m_extent = _extent;
                _slot.m_compute = _compute;
                vk::ImageView _sources[3];
                for (ui4 j = 0; j < _step.m_sources.size(); ++j)
                {
                    const auto _source = _step.m_sources[j];
                    const auto& _image = _source ? *m_graphSlots[steps[_source - 1].m_owner].m_target : *m_scene;
                    _sources[j] = *_image.m_view;
                    if (!_compute)
                    {
                        _slot.m_inputs->SetSource(*m_device, _sources[j], ScaleFilter::Linear, j);
                    }
                }
                if (_compute)
                {
                    const auto& _target = m_graphSlots[_step.m_owner].m_target;
                    const auto& _dst = _target ? *_target : *m_scratch;
                    _slot.m_bindings.Update(*m_device, *m_compute.m_sets, *m_horizontal.m_linear, _sources, *_dst.m_view);
                }
            }
        }

        void RunPost(std::span<const PostPass> passes, const CameraConstants& camera, bool deferred,
                     std::span<const RenderGraph::DynamicGraph::Step> steps)
        {
            using Access = vk::AccessFlagBits;
            using Stage = vk::PipelineStageFlagBits;
            const auto _cmd = m_commands.m_cmd;
            struct Parameters
            {
                float m_user[4];
                float m_projection[4];
                ui4 m_deferred;
            };
            static_assert(sizeof(Parameters) == 36);
            Parameters _params{};
            _params.m_deferred = ui4(deferred);
            std::memcpy(_params.m_projection, camera.m_projection, sizeof(_params.m_projection));
            constexpr auto _readers = Stage::eFragmentShader | Stage::eComputeShader;
            const auto _draw = [&](const PostPass& pass, const FullscreenPass& input, const Image2D& dst,
                                   vk::Extent2D extent)
            {
                SetViewport(extent);
                vk::ImageMemoryBarrier _barrier({}, Access::eColorAttachmentWrite, vk::ImageLayout::eUndefined,
                                                attachment, VK_QUEUE_FAMILY_IGNORED, VK_QUEUE_FAMILY_IGNORED,
                                                *dst.m_image, range);
                _cmd.pipelineBarrier(_readers, output, {}, {}, {}, _barrier);

                vk::RenderingAttachmentInfo _target;
                _target.imageView = *dst.m_view;
                _target.imageLayout = attachment;
                _target.loadOp = vk::AttachmentLoadOp::eDontCare;
                _target.storeOp = vk::AttachmentStoreOp::eStore;
                _cmd.beginRendering({ {}, { { 0, 0 }, extent }, 1, 0, 1, &_target });
                _cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, *m_postShaders.at(pass.m_shader).m_pipeline);
                // NOTE: Forward and trace shaders branch on m_deferred before reading set 1.
                const vk::DescriptorSet _sets[]{ input.m_set, deferred ? m_lighting.m_set : input.m_set };
                _cmd.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, *m_postLayout, 0, _sets, {});
                std::memcpy(_params.m_user, pass.m_parameters, sizeof(_params.m_user));
                _cmd.pushConstants(*m_postLayout, fragment, 0, sizeof(_params), &_params);
                _cmd.draw(3, 1, 0, 0);
                _cmd.endRendering();

                _barrier.oldLayout = attachment;
                _barrier.newLayout = sampled;
                _barrier.srcAccessMask = Access::eColorAttachmentWrite;
                _barrier.dstAccessMask = Access::eShaderRead;
                _cmd.pipelineBarrier(output, _readers, {}, {}, {}, _barrier);
            };

            for (size_t i = 0; i < steps.size(); ++i)
            {
                const auto& _slot = m_graphSlots[i];
                const auto& _target = m_graphSlots[steps[i].m_owner].m_target;
                const auto& _dst = _target ? *_target : *m_scratch;
                const auto& _pass = steps[i].m_pass;
                if (!_slot.m_compute)
                {
                    _draw(_pass, *_slot.m_inputs, _dst, _slot.m_extent);
                    continue;
                }

                constexpr auto _general = vk::ImageLayout::eGeneral;
                vk::ImageMemoryBarrier _write({}, Access::eShaderWrite, vk::ImageLayout::eUndefined, _general,
                                              VK_QUEUE_FAMILY_IGNORED, VK_QUEUE_FAMILY_IGNORED, *_dst.m_image, range);
                _cmd.pipelineBarrier(_readers, Stage::eComputeShader, {}, {}, {}, _write);
                m_compute.Dispatch(_cmd, *m_postShaders.at(_pass.m_shader).m_pipeline, _slot.m_bindings.m_set,
                                   _pass.m_parameters, _slot.m_extent);
                vk::ImageMemoryBarrier _read(Access::eShaderWrite, Access::eShaderRead, _general, sampled,
                                             VK_QUEUE_FAMILY_IGNORED, VK_QUEUE_FAMILY_IGNORED, *_dst.m_image, range);
                _cmd.pipelineBarrier(Stage::eComputeShader, _readers, {}, {}, {}, _read);
            }

            size_t _index = steps.empty() ? 0 : 1;
            for (const auto& pass : passes)
            {
                if (pass.Supports(deferred))
                {
                    const auto& _dst = _index % 2 ? *m_scene : *m_scratch;
                    _draw(pass, *m_postInputs[_index % 2], _dst, m_sceneExtent);
                    ++_index;
                }
            }
        }

        void Blur(bool horizontal)
        {
            SetViewport(m_bloomExtent);
            const auto _cmd = m_commands.m_cmd;
            vk::RenderingAttachmentInfo _target;
            _target.imageView = horizontal ? *m_bright->m_view : *m_glow->m_view;
            _target.imageLayout = attachment;
            _target.loadOp = vk::AttachmentLoadOp::eDontCare;
            _target.storeOp = vk::AttachmentStoreOp::eStore;
            _cmd.beginRendering({ {}, { { 0, 0 }, m_bloomExtent }, 1, 0, 1, &_target });

            const float _params[]{ horizontal ? 1.f / m_bloomExtent.width : 0.f,
                                   horizontal ? 0.f : 1.f / m_bloomExtent.height,
                                   horizontal ? m_settings.m_bloomThreshold : 0.f };
            const auto _set = horizontal ? m_horizontal.m_set : m_vertical.m_set;
            _cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, *m_horizontal.m_pipeline);
            _cmd.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, *m_horizontal.m_layout, 0, _set, {});
            _cmd.pushConstants(*m_horizontal.m_layout, fragment, 0, sizeof(_params), _params);
            _cmd.draw(3, 1, 0, 0);
        }

        void LightScene()
        {
            const auto _cmd = m_commands.m_cmd;
            vk::RenderingAttachmentInfo _target;
            _target.imageView = *m_scene->m_view;
            _target.imageLayout = attachment;
            _target.loadOp = vk::AttachmentLoadOp::eDontCare;
            _target.storeOp = vk::AttachmentStoreOp::eStore;
            vk::RenderingAttachmentInfo _depth;
            _depth.imageView = *m_depth->m_view;
            _depth.imageLayout = readOnlyDepth;
            _depth.loadOp = vk::AttachmentLoadOp::eLoad;
            _depth.storeOp = vk::AttachmentStoreOp::eNone;
            _cmd.beginRendering({ {}, { { 0, 0 }, m_sceneExtent }, 1, 0, 1, &_target, &_depth });
            _cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, *m_lighting.m_pipeline);
            _cmd.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, *m_lighting.m_layout, 0, m_lighting.m_set, {});
            _cmd.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, *m_lighting.m_layout, 1, m_lights.m_set, {});
            _cmd.draw(3, 1, 0, 0);
        }

        void BeginScene(Color01 background, bool opaque, bool deferred)
        {
            auto _cmd = m_commands.m_cmd;
            const auto& _color = m_multisample ? *m_multisample : *m_scene;
            vk::RenderingAttachmentInfo _target;
            _target.imageView = *_color.m_view;
            _target.imageLayout = attachment;
            _target.loadOp = vk::AttachmentLoadOp::eClear;
            _target.storeOp = vk::AttachmentStoreOp::eStore;
            _target.clearValue.color = vk::ClearColorValue(
                std::array<float, 4>{ background.R(), background.G(), background.B(), background.A() });

            if (m_multisample)
            {
                // NOTE: Only the resolved scene is sampled by the composite pass.
                _target.storeOp = vk::AttachmentStoreOp::eDontCare;
                _target.resolveMode = vk::ResolveModeFlagBits::eAverage;
                _target.resolveImageView = *m_scene->m_view;
                _target.resolveImageLayout = attachment;
            }

            if (!opaque)
            {
                _cmd.beginRendering({ {}, { { 0, 0 }, m_sceneExtent }, 1, 0, 1, &_target });
                return;
            }

            vk::RenderingAttachmentInfo _depth;
            _depth.imageView = *m_depth->m_view;
            _depth.imageLayout = depthLayout;
            _depth.loadOp = vk::AttachmentLoadOp::eClear;
            _depth.storeOp = deferred ? vk::AttachmentStoreOp::eStore : vk::AttachmentStoreOp::eDontCare;
            _depth.clearValue.depthStencil = vk::ClearDepthStencilValue(1.f, 0);
            vk::RenderingAttachmentInfo _targets[]{ _target, _target };
            if (deferred)
            {
                for (ui4 i = 0; i < 2; ++i)
                {
                    _targets[i].imageView = *m_gbuffer[i]->m_view;
                }
                // NOTE: Shading code zero preserves the background in the lighting pass.
                _targets[1].clearValue.color = vk::ClearColorValue(std::array<float, 4>{});
            }
            _cmd.beginRendering({ {}, { { 0, 0 }, m_sceneExtent }, 1, 0, deferred ? 2u : 1u, _targets, &_depth });
        }

        void UploadPendingResources()
        {
            auto _cmd = m_commands.m_cmd;
            for (auto* instances : m_commands.m_instances)
            {
                if (instances->m_staging)
                {
                    vk::BufferCopy _region(0, 0, sizeof(Matrix4x4) * instances->m_count);
                    _cmd.copyBuffer(*instances->m_staging->m_buffer, *instances->m_models.m_buffer, _region);
                    m_commands.m_transfers.push_back(std::move(instances->m_staging));
                }
            }

            for (auto* mesh : m_commands.m_resolved)
            {
                if (mesh && mesh->m_staging)
                {
                    mesh->Upload(_cmd);
                    m_commands.m_transfers.push_back(std::move(mesh->m_staging));
                }
            }

            if (!m_commands.m_transfers.empty())
            {
                const vk::MemoryBarrier _ready(vk::AccessFlagBits::eTransferWrite,
                                               vk::AccessFlagBits::eVertexAttributeRead |
                                                   vk::AccessFlagBits::eIndexRead | vk::AccessFlagBits::eShaderRead);
                _cmd.pipelineBarrier(vk::PipelineStageFlagBits::eTransfer,
                                     vk::PipelineStageFlagBits::eVertexInput |
                                         vk::PipelineStageFlagBits::eVertexShader |
                                         vk::PipelineStageFlagBits::eComputeShader,
                                     {}, _ready, {}, {});
            }

            for (auto* texture : m_commands.m_textures)
            {
                if (texture && texture->m_staging)
                {
                    texture->Upload(_cmd);
                    m_commands.m_transfers.push_back(std::move(texture->m_staging));
                }
            }
        }

        void BindAndDraw(vk::Pipeline pipeline, vk::PipelineLayout layout, const auto& constants, vk::Buffer vertices,
                         vk::Buffer indices, vk::DeviceSize offset, ui4 count, vk::Buffer indirect = {},
                         bool shadow = false)
        {
            auto _cmd = m_commands.m_cmd;
            _cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, pipeline);
            _cmd.pushConstants(layout, vertex, 0, sizeof(constants), &constants);
            _cmd.bindVertexBuffers(0, vertices, vk::DeviceSize{ 0 });
            _cmd.bindIndexBuffer(indices, offset, vk::IndexType::eUint32);
            if (indirect)
            {
                constexpr auto _stride = sizeof(VkDrawIndexedIndirectCommand);
                _cmd.drawIndexedIndirect(indirect, shadow ? _stride : 0, 1, _stride);
            }
            else
            {
                _cmd.drawIndexed(count, 1, 0, 0, 0);
            }
        }

        template <class T>
        void DrawIndexed(vk::Pipeline pipeline, size_t pass, std::span<const T> vertices, std::span<const ui4> indices,
                         vk::PipelineLayout layout, const auto& constants)
        {
            auto& _geometry = m_commands.m_geometry[pass];
            _geometry.m_vertices.Upload(m_gpu, *m_device, vertices, vk::BufferUsageFlagBits::eVertexBuffer);
            _geometry.m_indices.Upload(m_gpu, *m_device, indices, vk::BufferUsageFlagBits::eIndexBuffer);

            BindAndDraw(pipeline, layout, constants, *_geometry.m_vertices.m_buffer, *_geometry.m_indices.m_buffer, 0,
                        static_cast<ui4>(indices.size()));
        }

        void Draw2D(vk::Pipeline pipeline, size_t pass, std::span<const Vertex2D> vertices,
                    std::span<const ui4> indices)
        {
            if (indices.empty())
            {
                return;
            }

            Point2D _scale{ 2.f / m_swapchain.m_extent.width, 2.f / m_swapchain.m_extent.height };
            DrawIndexed(pipeline, pass, vertices, indices, *m_layout, _scale);
        }

        vk::UniquePipeline CreatePipeline(vk::Format format, vk::PipelineLayout layout,
                                          std::span<const ui4> vertexShader, std::span<const ui4> fragmentShader,
                                          PipelineKind kind,
                                          vk::SampleCountFlagBits samples = vk::SampleCountFlagBits::e1,
                                          vk::Format depthFormat = vk::Format::eUndefined)
        {
            const bool _geometry = kind == PipelineKind::Geometry;
            const bool _shadow = kind == PipelineKind::Shadow;
            const bool _transparent = kind == PipelineKind::Transparent;
            const bool _depthOnly = kind == PipelineKind::ForwardDepth;
            const bool _equal = kind == PipelineKind::ForwardEqual;
            const bool _mesh = _shadow || _geometry || kind == PipelineKind::Opaque || _transparent || _depthOnly || _equal;
            const bool _fullscreen = kind == PipelineKind::Composite;
            const bool _mask = kind == PipelineKind::Mask;

            auto _vs = m_device->createShaderModuleUnique({ {}, vertexShader.size_bytes(), vertexShader.data() });
            vk::UniqueShaderModule _fs;
            if (!_shadow && !_depthOnly)
            {
                _fs = m_device->createShaderModuleUnique({ {}, fragmentShader.size_bytes(), fragmentShader.data() });
            }
            vk::PipelineShaderStageCreateInfo _stages[] = {
                { {}, vertex, *_vs, "main" }, { {}, vk::ShaderStageFlagBits::eFragment, _fs.get(), "main" }
            };

            const auto _stride = _mesh ? sizeof(Vertex3D) : _mask ? sizeof(MaskVertex) : sizeof(Vertex2D);
            vk::VertexInputBindingDescription _binding(0, static_cast<ui4>(_stride), vk::VertexInputRate::eVertex);
            vk::VertexInputAttributeDescription _attributes[] = {
                { 0, 0, _mesh ? vk::Format::eR32G32B32Sfloat : vk::Format::eR32G32Sfloat, 0 },
                { 1, 0, vk::Format::eR32G32B32A32Sfloat,
                  static_cast<ui4>(_mesh ? offsetof(Vertex3D, m_color) : offsetof(Vertex2D, m_color)) },
                { 2, 0, vk::Format::eR32G32Sfloat,
                  static_cast<ui4>(_mask ? offsetof(MaskVertex, m_uv) : offsetof(Vertex3D, m_u)) },
                { 3, 0, vk::Format::eR32G32B32Sfloat, offsetof(Vertex3D, m_normal) }
            };
            const ui4 _attributeCount = _fullscreen ? 0 : _shadow ? 1 : _mesh ? 4 : _mask ? 3 : 2;
            vk::PipelineVertexInputStateCreateInfo _input({}, _fullscreen ? 0u : 1u, &_binding, _attributeCount,
                                                          _attributes);
            vk::PipelineInputAssemblyStateCreateInfo _assembly({}, vk::PrimitiveTopology::eTriangleList);

            // NOTE: Resizing a target does not change the pipeline's shader or attachment formats.
            constexpr vk::DynamicState _states[] = { vk::DynamicState::eViewport, vk::DynamicState::eScissor };
            vk::PipelineDynamicStateCreateInfo _dynamic({}, 2, _states);
            vk::PipelineViewportStateCreateInfo _view({}, 1, nullptr, 1, nullptr);
            vk::PipelineRasterizationStateCreateInfo _raster;
            _raster.lineWidth = 1;
            vk::PipelineMultisampleStateCreateInfo _samples({}, samples);

            using Factor = vk::BlendFactor;
            const bool _alpha = kind == PipelineKind::Flat || _mask || _transparent;
            vk::PipelineColorBlendAttachmentState _blend(_alpha, Factor::eSrcAlpha,
                                                         Factor::eOneMinusSrcAlpha, vk::BlendOp::eAdd, Factor::eOne,
                                                         Factor::eOneMinusSrcAlpha, vk::BlendOp::eAdd,
                                                         vk::ColorComponentFlags(0xf));
            if (_depthOnly)
            {
                _blend.colorWriteMask = vk::ColorComponentFlags{};
            }
            const ui4 _count = _shadow ? 0u : _geometry ? 2u : 1u;
            const vk::PipelineColorBlendAttachmentState _blends[]{ _blend, _blend };
            const vk::Format _formats[]{ _geometry ? gbufferFormat : format, _geometry ? gbufferFormat : format };
            vk::PipelineColorBlendStateCreateInfo _colors({}, false, {}, _count, _blends);

            vk::PipelineRenderingCreateInfo _rendering(0, _count, _formats);
            vk::GraphicsPipelineCreateInfo _info({}, _shadow || _depthOnly ? 1u : 2u, _stages, &_input, &_assembly, nullptr, &_view,
                                                 &_raster, &_samples, nullptr, &_colors, &_dynamic, layout);
            vk::PipelineDepthStencilStateCreateInfo _depth;
            if (depthFormat != vk::Format::eUndefined)
            {
                _depth.depthTestEnable = _mesh;
                _depth.depthWriteEnable = _mesh && !_transparent && !_equal;
                // NOTE: At identical depth, the last opaque fragment wins with or without the prepass.
                _depth.depthCompareOp = _equal                  ? vk::CompareOp::eEqual
                                      : _shadow || _transparent ? vk::CompareOp::eLess
                                                                : vk::CompareOp::eLessOrEqual;
                _rendering.depthAttachmentFormat = depthFormat;
                _info.pDepthStencilState = &_depth;
            }

            _info.pNext = &_rendering;
#ifdef _DEBUG
            ++m_display.m_pipelineCount;
#endif
            return m_device->createGraphicsPipelineUnique(*m_cache, _info).value;
        }

        void SetViewport(vk::Extent2D extent)
        {
            m_commands.m_cmd.setViewport(0, vk::Viewport(0, 0, float(extent.width), float(extent.height), 0, 1));
            m_commands.m_cmd.setScissor(0, vk::Rect2D({}, extent));
        }

        void PrepareScene(bool singleSample, bool debug, size_t postCount, bool storage)
        {
            const auto _output = m_swapchain.m_extent;
            const float _scale = std::min({ m_settings.m_renderScale, float(m_maxSceneExtent.width) / _output.width,
                                            float(m_maxSceneExtent.height) / _output.height });
            const vk::Extent2D _extent(std::max(1u, ui4(_output.width * _scale + 0.5f)),
                                       std::max(1u, ui4(_output.height * _scale + 0.5f)));
            const bool _resize = !m_scene || _extent != m_sceneExtent;
            if (_resize)
            {
                m_scene = std::make_unique<Image2D>(
                    m_gpu, *m_device, _extent, sceneFormat,
                    vk::ImageUsageFlagBits::eColorAttachment | vk::ImageUsageFlagBits::eSampled, range);
                m_sceneExtent = _extent;
                m_display.m_sceneWidth = _extent.width;
                m_display.m_sceneHeight = _extent.height;
            }

            if (_resize || m_settings.m_path == RenderingPath::Forward)
            {
                m_gbuffer = {};
            }
            const auto _count = singleSample ? 1u : m_display.SelectSampleCount(m_settings.m_samples);
            if (_resize || _count != m_display.m_samples)
            {
                m_multisample.reset();
                m_depth.reset();
                m_gbuffer = {};
                m_samples = static_cast<vk::SampleCountFlagBits>(_count);
                if (_count > 1)
                {
                    m_multisample =
                        std::make_unique<Image2D>(m_gpu, *m_device, _extent, sceneFormat,
                                                  vk::ImageUsageFlagBits::eColorAttachment, range, m_samples);
                }

                m_display.m_samples = _count;
            }

            const bool _odd = postCount % 2 != 0;
            const bool _rebind = _resize || _odd != m_useScratch || storage != m_storageScratch;
            if (!postCount)
            {
                m_scratch.reset();
            }
            else if (_resize || !m_scratch || storage != m_storageScratch)
            {
                auto _usage = vk::ImageUsageFlagBits::eColorAttachment | vk::ImageUsageFlagBits::eSampled;
                if (storage)
                {
                    _usage |= vk::ImageUsageFlagBits::eStorage;
                }
                m_scratch = std::make_unique<Image2D>(m_gpu, *m_device, _extent, sceneFormat, _usage, range);
                for (ui4 i = 0; i < 3; ++i)
                {
                    m_postInputs[0]->SetSource(*m_device, *m_scene->m_view, ScaleFilter::Linear, i);
                    m_postInputs[1]->SetSource(*m_device, *m_scratch->m_view, ScaleFilter::Linear, i);
                }
            }
            m_storageScratch = storage;
            m_useScratch = _odd;
            const auto _source = _odd ? *m_scratch->m_view : *m_scene->m_view;
            const bool _bloom = !debug && m_settings.m_bloomStrength > 0.f;
            if (_resize || _bloom != bool(m_glow))
            {
                if (_bloom)
                {
                    m_bloomExtent = vk::Extent2D((_extent.width + 1) / 2, (_extent.height + 1) / 2);
                    constexpr auto _usage = vk::ImageUsageFlagBits::eColorAttachment | vk::ImageUsageFlagBits::eSampled;
                    m_bright = std::make_unique<Image2D>(m_gpu, *m_device, m_bloomExtent, sceneFormat, _usage, range);
                    m_glow = std::make_unique<Image2D>(m_gpu, *m_device, m_bloomExtent, sceneFormat, _usage, range);
                    m_horizontal.SetSource(*m_device, _source, ScaleFilter::Linear);
                    m_vertical.SetSource(*m_device, *m_bright->m_view, ScaleFilter::Linear);
                }
                else
                {
                    m_bright.reset();
                    m_glow.reset();
                }

                // NOTE: Keep the second sampler valid even when bloom is disabled.
                m_composite.SetSource(*m_device, _bloom ? *m_glow->m_view : *m_scene->m_view, ScaleFilter::Linear, 1);
            }
            else if (_bloom && _rebind)
            {
                m_horizontal.SetSource(*m_device, _source, ScaleFilter::Linear);
            }

            if (_rebind || m_boundFilter != m_settings.m_filter)
            {
                m_composite.SetSource(*m_device, _source, m_settings.m_filter);
                m_boundFilter = m_settings.m_filter;
            }
        }

        vk::PresentModeKHR SelectPresentMode()
        {
            const auto _modes = m_gpu.getSurfacePresentModesKHR(*m_surface);
            const auto _requested = m_settings.m_presentMode;
            const auto _mode = _requested == PresentMode::Immediate ? vk::PresentModeKHR::eImmediate
                               : _requested == PresentMode::Mailbox ? vk::PresentModeKHR::eMailbox
                                                                    : vk::PresentModeKHR::eFifo;
            if (std::find(_modes.begin(), _modes.end(), _mode) != _modes.end())
            {
                m_display.m_presentMode = _requested;
                return _mode;
            }

            m_display.m_presentMode = PresentMode::Fifo;
            return vk::PresentModeKHR::eFifo;
        }

        bool Resize()
        {
            auto _caps = m_gpu.getSurfaceCapabilitiesKHR(*m_surface);
            m_swapchain.m_extent = _caps.currentExtent;
            if (!m_swapchain.m_extent.width || !m_swapchain.m_extent.height)
            {
                return false;
            }

            m_device->waitIdle();

            auto _formats = m_gpu.getSurfaceFormatsKHR(*m_surface);
            auto _format = _formats.at(0);
            for (auto f : _formats)
            {
                if (f.format == vk::Format::eB8G8R8A8Unorm)
                {
                    _format = f;
                }
            }

            const auto _mode = SelectPresentMode();
            ui4 _count = _caps.minImageCount + 1;
            if (_mode == vk::PresentModeKHR::eMailbox)
            {
                _count = std::max(3u, _count);
            }

            if (_caps.maxImageCount)
            {
                _count = std::min(_count, _caps.maxImageCount);
            }
            vk::SwapchainCreateInfoKHR _info(
                {}, *m_surface, _count, _format.format, _format.colorSpace, m_swapchain.m_extent, 1,
                vk::ImageUsageFlagBits::eColorAttachment, vk::SharingMode::eExclusive, 0, nullptr,
                _caps.currentTransform, vk::CompositeAlphaFlagBitsKHR::eOpaque, _mode, true, m_swapchain.m_chain.get());

            m_swapchain.m_views.clear();
            m_swapchain.m_ready.clear();
            m_swapchain.m_chain = m_device->createSwapchainKHRUnique(_info);
            m_swapchain.m_images = m_device->getSwapchainImagesKHR(*m_swapchain.m_chain);
            for (auto image : m_swapchain.m_images)
            {
                m_swapchain.m_views.push_back(
                    m_device->createImageViewUnique({ {}, image, vk::ImageViewType::e2D, _format.format, {}, range }));
                m_swapchain.m_ready.push_back(m_device->createSemaphoreUnique({}));
            }

            if (_format.format != m_outputFormat)
            {
                m_maskPipeline.reset();
                m_overlay = CreatePipeline(_format.format, *m_layout, vertexCode, fragmentCode, PipelineKind::Flat);
                m_composite.m_pipeline = CreatePipeline(_format.format, *m_composite.m_layout, compositeVertex,
                                                        compositeFragment, PipelineKind::Composite);
                m_store.Save(*m_device, *m_cache);
                m_outputFormat = _format.format;
            }

            m_display.m_outputWidth = m_swapchain.m_extent.width;
            m_display.m_outputHeight = m_swapchain.m_extent.height;
            m_display.m_imageCount = static_cast<ui4>(m_swapchain.m_images.size());
            m_swapchain.m_dirty = false;

            return true;
        }
    };

    RenderContext::RenderContext(HWND window)
        : m_state(std::make_unique<State>(window))
    {
    }
    RenderContext::~RenderContext() = default;

    bool RenderContext::SetSettings(const GraphicsSettings& settings) noexcept
    {
        if (!settings.IsValid())
        {
            return false;
        }

        if (m_state->m_settings.m_presentMode != settings.m_presentMode)
        {
            m_state->m_swapchain.m_dirty = true;
        }

        m_state->m_settings = settings;
        return true;
    }

    GraphicsSettings RenderContext::GetSettings() const noexcept
    {
        return m_state->m_settings;
    }

    DisplayInfo RenderContext::GetDisplayInfo() const noexcept
    {
        return m_state->m_display;
    }

    TextureHandle RenderContext::CreateTexture(ui4 width, ui4 height, std::span<const Color32> pixels)
    {
        const auto _limit = m_state->m_gpu.getProperties().limits.maxImageDimension2D;
        if (!width || !height || width > _limit || height > _limit || ui8(width) * height != pixels.size())
        {
            throw std::invalid_argument("Invalid RGBA8 texture dimensions or pixel count");
        }

        static std::atomic<ui8> _next{ 1 };
        const auto _handle = static_cast<TextureHandle>(_next.fetch_add(1, std::memory_order_relaxed));
        auto _texture =
            std::make_unique<Texture>(m_state->m_gpu, *m_state->m_device, m_state->m_bindings, width, height, pixels);
        m_state->m_textures.emplace(_handle, std::move(_texture));
        return _handle;
    }

    void RenderContext::DestroyTexture(TextureHandle texture)
    {
        auto _it = m_state->m_textures.find(texture);
        if (_it == m_state->m_textures.end())
        {
            throw std::invalid_argument("Unknown texture handle");
        }

        m_state->m_commands.m_retiredTextures.push_back(std::move(_it->second));
        m_state->m_textures.erase(_it);
    }

    InstanceHandle RenderContext::CreateInstances(std::span<const Matrix4x4> models)
    {
        const auto _limits = m_state->m_gpu.getProperties().limits;
        if (models.empty() || models.size_bytes() > _limits.maxStorageBufferRange ||
            models.size() > 64ull * _limits.maxComputeWorkGroupCount[0])
        {
            throw std::invalid_argument("Invalid instance batch size");
        }

        for (const auto& model : models)
        {
            const auto& _m = model.m_values;
            if (!model.IsAffine() || !std::ranges::all_of(_m, [](float value) { return std::isfinite(value); }))
            {
                throw std::invalid_argument("Instance transforms must be finite affine matrices");
            }
        }

        static std::atomic<ui8> _next{ 1 };
        const auto _handle = static_cast<InstanceHandle>(_next.fetch_add(1, std::memory_order_relaxed));
        auto _data = std::make_unique<Vulkan::InstanceData>(m_state->m_gpu, *m_state->m_device, models);
        m_state->m_instances.emplace(_handle, std::move(_data));
        return _handle;
    }

    void RenderContext::DestroyInstances(InstanceHandle instances)
    {
        auto _it = m_state->m_instances.find(instances);
        if (_it == m_state->m_instances.end())
        {
            throw std::invalid_argument("Unknown instance handle");
        }

        m_state->m_commands.m_retiredInstances.push_back(std::move(_it->second));
        m_state->m_instances.erase(_it);
    }

    PostShader RenderContext::CreatePostShader(std::span<const ui4> spirv, TargetFormat format,
                                                PostStage stage)
    {
        if (spirv.size() < 5 || spirv.front() != 0x07230203u)
        {
            throw std::invalid_argument("Expected a SPIR-V module");
        }
        auto& _s = *m_state;
        using Feature = vk::FormatFeatureFlagBits;
        const bool _compute = stage == PostStage::Compute;
        if ((_compute && format != TargetFormat::RGBA16Float) || (!_compute && stage != PostStage::Fragment))
        {
            throw std::invalid_argument("Compute passes require an RGBA16Float storage image");
        }
        auto _required = Feature::eColorAttachment | Feature::eSampledImage | Feature::eSampledImageFilterLinear;
        if (_compute)
        {
            _required |= Feature::eStorageImage;
        }
        const auto _format = ColorFormat(format);
        if ((_s.m_gpu.getFormatProperties(_format).optimalTilingFeatures & _required) != _required)
        {
            throw std::invalid_argument("Unsupported render target format");
        }

        for (auto& input : _s.m_postInputs)
        {
            if (!input)
            {
                input = std::make_unique<FullscreenPass>(*_s.m_device, 3);
            }
        }

        static std::atomic<ui8> _next{ 1 };
        if (!_s.m_postLayout)
        {
            const vk::DescriptorSetLayout _layouts[]{ *_s.m_postInputs[0]->m_setLayout, *_s.m_lighting.m_setLayout };
            const vk::PushConstantRange _range(fragment, 0, 36);
            _s.m_postLayout = _s.m_device->createPipelineLayoutUnique({ {}, 2, _layouts, 1, &_range });
        }
        const auto _id = static_cast<PostShader>(_next.fetch_add(1, std::memory_order_relaxed));
        auto _pipeline = _compute ? _s.m_compute.Create(*_s.m_device, *_s.m_cache, spirv)
                                  : _s.CreatePipeline(_format, *_s.m_postLayout, compositeVertex, spirv,
                                                      PipelineKind::Composite);
        _s.m_postShaders.emplace(_id, State::PostPipeline{ format, _compute, std::move(_pipeline) });
        return _id;
    }

    void RenderContext::DestroyPostShader(PostShader shader)
    {
        auto& _s = *m_state;
        if (_s.m_device->waitForFences(*_s.m_finished, true, UINT64_MAX) != vk::Result::eSuccess)
        {
            throw std::runtime_error("Frame fence timeout");
        }
        _s.m_postShaders.erase(shader);
    }

    MeshHandle RenderContext::CreateMesh(std::span<const Vertex3D> vertices, std::span<const ui4> indices)
    {
        if (indices.empty() || indices.size() % 3 != 0 || indices.size() > UINT32_MAX)
        {
            throw std::invalid_argument("Expected a nonempty triangle list");
        }

        for (auto index : indices)
        {
            if (index >= vertices.size())
            {
                throw std::out_of_range("Mesh index exceeds vertex count");
            }
        }

        // NOTE: Never alias a handle issued by another context or a previously destroyed mesh.
        static std::atomic<ui8> _next{ 1 };
        const auto _handle = static_cast<MeshHandle>(_next.fetch_add(1, std::memory_order_relaxed));
        auto _mesh = std::make_unique<StaticMesh>(m_state->m_gpu, *m_state->m_device, vertices, indices);
        m_state->m_meshes.emplace(_handle, std::move(_mesh));
        return _handle;
    }

    void RenderContext::DestroyMesh(MeshHandle mesh)
    {
        auto _it = m_state->m_meshes.find(mesh);
        if (_it == m_state->m_meshes.end())
        {
            throw std::invalid_argument("Unknown mesh handle");
        }

        // NOTE: A submitted frame can still reference this allocation.
        m_state->m_commands.m_retired.push_back(std::move(_it->second));
        m_state->m_meshes.erase(_it);
    }

    bool RenderContext::Render(Color01 background, const Renderer2D& batch)
    {
        return Render(background, std::span<const Renderer2D>(&batch, 1));
    }

    bool RenderContext::Render(Color01 background, std::span<const Renderer2D> passes)
    {
        return Render(background, passes, CompositeEffect::Copy, {});
    }

    bool RenderContext::Render(Color01 background, std::span<const Renderer2D> scene, CompositeEffect effect,
                               std::span<const Renderer2D> overlays, const Renderer3D* opaque, const TraceScene* trace,
                               std::span<const PostPass> post, RenderGraph::DynamicGraph* graph, const MaskBatch* masks)
    {
        auto& _s = *m_state;
        auto& _swap = _s.m_swapchain;
        RECT _rect{};
        GetClientRect(_s.m_window, &_rect);

        if (IsIconic(_s.m_window) || !_rect.right || !_rect.bottom)
        {
            _swap.m_dirty = true;
            return false;
        }

        if (_swap.m_dirty || _swap.m_extent.width != ui4(_rect.right) || _swap.m_extent.height != ui4(_rect.bottom))
        {
            if (!_s.Resize())
            {
                return false;
            }
        }

        if (_s.m_device->waitForFences(*_s.m_finished, true, UINT64_MAX) != vk::Result::eSuccess)
        {
            throw std::runtime_error("Frame fence timeout");
        }

        // NOTE: The previous frame no longer references the scene images or sampler descriptor.
        auto& _lists = _s.m_commands.m_lists;
        if (opaque)
        {
            opaque->BuildLists(_lists, _s.m_settings.m_shadowResolution != 0);
        }
        else
        {
            _lists.Clear();
        }
        const auto _meshCount = _lists.m_sources.size();
        const ui4 _shadowSize = _lists.m_shadow.empty() ? 0 : _s.m_settings.m_shadowResolution;
        const bool _deferred = _meshCount && _s.m_settings.m_path == RenderingPath::Deferred;
#ifdef _DEBUG
        const ui4 _viewMode = ui4(_s.m_settings.m_debugView);
#else
        constexpr ui4 _viewMode = 0;
#endif
        const bool _debug = _meshCount && _viewMode != 0;
        if (trace && (_meshCount || !trace->IsValid()))
        {
            throw std::invalid_argument("Expected a valid trace scene without raster meshes");
        }

        if (_debug)
        {
            post = {};
        }
        std::span<const RenderGraph::DynamicGraph::Step> _steps;
        if (graph && !_debug)
        {
            _steps = graph->Compile(_deferred);
            for (const auto& step : _steps)
            {
                const auto _shader = _s.m_postShaders.find(step.m_pass.m_shader);
                if (_shader == _s.m_postShaders.end() || _shader->second.m_format != step.m_format ||
                    (step.m_kind == RenderGraph::PassKind::Compute && !_shader->second.m_compute) ||
                    (step.m_kind == RenderGraph::PassKind::Raster && _shader->second.m_compute) ||
                    (_shader->second.m_compute && step.m_pass.m_input == PostInput::RequireGBuffer))
                {
                    throw std::invalid_argument("Incompatible graph shader, target format or G-buffer input");
                }
            }
        }
        size_t _postCount = _steps.empty() ? 0 : 1;
        for (const auto& pass : post)
        {
            _postCount += pass.Supports(_deferred);
            const auto _shader = _s.m_postShaders.find(pass.m_shader);
            if (_shader == _s.m_postShaders.end() || _shader->second.m_compute ||
                _shader->second.m_format != TargetFormat::RGBA16Float)
            {
                throw std::invalid_argument("Expected an HDR post shader");
            }
        }
        const bool _storage = !_steps.empty() && _s.m_postShaders.at(_steps.back().m_pass.m_shader).m_compute;
        _s.PrepareScene(_deferred || trace, _debug, _postCount, _storage);
        _s.PrepareGraph(_steps);
        _s.m_tracer.Prepare(_s.m_gpu, *_s.m_device, _s.m_sceneExtent, trace);
        _s.m_display.m_traceSamples = _s.m_tracer.m_samples;
        auto& _frame = _s.m_commands;
        _frame.m_transfers.clear();
        _frame.m_retired.clear();
        auto& _instancing = _s.m_instancing;
#ifdef _DEBUG
        _s.m_timer.Read(*_s.m_device, _s.m_display.m_timings);
        _instancing.ReadStats(_s.m_display);
#endif
        _frame.m_retiredInstances.clear();
        _frame.m_instances.clear();
        _frame.m_resolved.clear();
        _frame.m_retiredTextures.clear();
        _frame.m_textures.clear();

        auto _dynamicCount = scene.size() + overlays.size();
        CameraConstants _camera{};
        if (_meshCount)
        {
            for (auto source : _lists.m_sources)
            {
                const auto& _draw = opaque->m_draws[source];
                if (!_draw.m_material.IsValid())
                {
                    throw std::invalid_argument("Invalid surface material");
                }

                Texture* _texture = nullptr;
                if (_draw.m_material.m_texture != TextureHandle::None)
                {
                    const auto _found = _s.m_textures.find(_draw.m_material.m_texture);
                    if (_found == _s.m_textures.end())
                    {
                        throw std::invalid_argument("Unknown texture handle");
                    }

                    _texture = _found->second.get();
                }

                _frame.m_textures.push_back(_texture);
                if (_draw.m_mesh == MeshHandle::Invalid && !_draw.m_indices.empty())
                {
                    _frame.m_resolved.push_back(nullptr);
                    ++_dynamicCount;
                    continue;
                }

                const auto _it = _s.m_meshes.find(_draw.m_mesh);
                if (_it == _s.m_meshes.end())
                {
                    throw std::invalid_argument("Unknown mesh handle");
                }

                _frame.m_resolved.push_back(_it->second.get());
                if (_draw.m_instances != InstanceHandle::Invalid)
                {
                    const auto _found = _s.m_instances.find(_draw.m_instances);
                    if (_found == _s.m_instances.end())
                    {
                        throw std::invalid_argument("Unknown instance handle");
                    }

                    const auto _slot = _frame.m_instances.size();
                    if (_slot == _instancing.m_batches.size())
                    {
                        _instancing.m_batches.emplace_back(*_s.m_device, *_instancing.m_layout);
                    }
                    _instancing.m_batches[_slot].Prepare(_s.m_gpu, *_s.m_device, *_found->second,
                                                         _it->second->m_indexCount);
                    _frame.m_instances.push_back(_found->second.get());
                }
            }

            const auto& _lens = opaque->m_camera;
            if (!(_lens.m_near > 0 && _lens.m_far > _lens.m_near && std::isfinite(_lens.m_far) &&
                  _lens.m_verticalFov > 0 && _lens.m_verticalFov < 3.14159265f))
            {
                throw std::invalid_argument("Invalid perspective parameters");
            }

            const float _y = 1.f / std::tan(_lens.m_verticalFov * 0.5f);
            const float _z = _lens.m_far / (_lens.m_far - _lens.m_near);
            _camera.m_projection[0] = _y * _swap.m_extent.height / _swap.m_extent.width;
            _camera.m_projection[1] = _y;
            _camera.m_projection[2] = _z;
            _camera.m_projection[3] = -_lens.m_near * _z;
        }

        if (_meshCount)
        {
            if (!opaque->m_lighting.IsValid() || !std::isfinite(opaque->m_studioIntensity) ||
                opaque->m_studioIntensity < 0.f)
            {
                throw std::invalid_argument("Invalid light configuration");
            }
            _s.PrepareGeometry(_deferred);
            LightData _lights{ opaque->m_lighting, _shadowSize, _viewMode,
                               opaque->m_camera.m_far };
            _lights.m_studio[0] = opaque->m_studioIntensity;
            std::memcpy(_lights.m_projection, _camera.m_projection, sizeof(_lights.m_projection));
            _s.m_lights.Update(_s.m_gpu, *_s.m_device, _s.m_depthFormat, *_s.m_lighting.m_nearest, _lights);
        }
        const auto& _pipelines = _s.m_variants[std::countr_zero(_s.m_display.m_samples)];
        Texture* _atlas = nullptr;
        if (masks && !masks->m_indices.empty())
        {
            _atlas = _s.m_textures.at(masks->m_atlas).get();
            _frame.m_textures.push_back(_atlas);
            if (!_s.m_maskPipeline)
            {
                static constexpr ui4 _maskVertex[] =
#include "mask2d.vert.inc"
                    ;
                static constexpr ui4 _maskFragment[] =
#include "mask2d.frag.inc"
                    ;
                _s.m_maskPipeline = _s.CreatePipeline(_s.m_outputFormat, *_s.m_maskLayout, _maskVertex,
                                                       _maskFragment, PipelineKind::Mask);
            }
        }
        _frame.m_geometry.resize(_dynamicCount + (_atlas ? 1 : 0));
        _frame.m_transfers.reserve(_meshCount * 2 + _frame.m_instances.size());

        // NOTE: Upload each dynamic mesh once before either pass consumes it.
        auto _slot = scene.size() + overlays.size();
        for (size_t i = 0; i < _meshCount; ++i)
        {
            if (!_frame.m_resolved[i])
            {
                const auto& _draw = opaque->m_draws[_lists.m_sources[i]];
                auto& _geometry = _frame.m_geometry[_slot++];
                _geometry.m_vertices.Upload(_s.m_gpu, *_s.m_device, _draw.m_vertices,
                                            vk::BufferUsageFlagBits::eVertexBuffer);
                _geometry.m_indices.Upload(_s.m_gpu, *_s.m_device, _draw.m_indices,
                                           vk::BufferUsageFlagBits::eIndexBuffer);
            }
        }

        try
        {
            auto _result = _s.m_device->acquireNextImageKHR(*_swap.m_chain, UINT64_MAX, *_s.m_acquired);
            _swap.m_index = _result.value;
            _swap.m_dirty = _result.result == vk::Result::eSuboptimalKHR;
        }
        catch (const vk::OutOfDateKHRError&)
        {
            _swap.m_dirty = true;
            return false;
        }

        auto _cmd = _s.m_commands.m_cmd;
        _s.m_device->resetCommandPool(*_s.m_commands.m_pool);
        _cmd.begin({ vk::CommandBufferUsageFlagBits::eOneTimeSubmit });
#ifdef _DEBUG
        _s.m_timer.Begin(_cmd, _s.m_settings.m_gpuTiming);
#endif
        _s.UploadPendingResources();
#ifdef _DEBUG
        _s.m_timer.Mark(_cmd, &GpuTimings::m_uploadMs);
#endif

        if (!_frame.m_instances.empty())
        {
            ui4 _batch = 0;
            for (size_t i = 0; i < _meshCount; ++i)
            {
                const auto& _draw = opaque->m_draws[_lists.m_sources[i]];
                if (_draw.m_instances != InstanceHandle::Invalid)
                {
                    const Vulkan::CullConstants _constants{
                        _draw.m_modelView,      _frame.m_resolved[i]->m_bounds,      opaque->m_camera.m_near,
                        opaque->m_camera.m_far, _frame.m_instances[_batch]->m_count, ui4(_s.m_settings.m_frustumCulling)
                    };
                    _instancing.Dispatch(_cmd, _s.m_lights.m_set, _batch++, _constants);
                }
            }
            Vulkan::InstancePipeline::Finish(_cmd);
#ifdef _DEBUG
            _s.m_timer.Mark(_cmd, &GpuTimings::m_cullMs);
#endif
        }

        const bool _prepass = !_deferred && !_lists.m_opaque.empty() && _s.m_settings.m_forward.m_depthPrepass;
        const auto& _surfaces = _deferred ? _s.m_deferred : _prepass ? _pipelines.m_equal : _pipelines.m_forward;
        if (_meshCount && _s.m_lights.m_pendingFallback)
        {
            // NOTE: Transition the unused 1x1 binding once, without recording a shadow pass.
            vk::ImageMemoryBarrier _ready({}, vk::AccessFlagBits::eShaderRead, vk::ImageLayout::eUndefined, sampled,
                                          VK_QUEUE_FAMILY_IGNORED, VK_QUEUE_FAMILY_IGNORED,
                                          *_s.m_lights.m_shadow->m_image, depthRange);
            _cmd.pipelineBarrier(vk::PipelineStageFlagBits::eTopOfPipe, vk::PipelineStageFlagBits::eFragmentShader, {},
                                 {}, {}, _ready);
        }

        vk::DescriptorSet _bound;
        const auto _drawMesh = [&](size_t index, size_t slot, const Vulkan::InstanceBatch* batch, bool shadow,
                                   const State::SurfacePipelines& surfaces, bool depthOnly = false)
        {
            const auto& _draw = opaque->m_draws[_lists.m_sources[index]];
            const auto _set = batch ? batch->m_set : _instancing.m_direct->m_set;
            if (_set != _bound)
            {
                _cmd.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, *_s.m_meshLayout, 2, _set, {});
                _bound = _set;
            }

            _camera.m_instanceStart = batch ? 1u + (shadow ? batch->m_count : 0u) : 0u;
            _camera.m_modelView = _draw.m_modelView;
            _camera.m_tint = _draw.m_material.m_tint;
            _camera.m_surface[0] = static_cast<float>(_draw.m_material.m_shading);
            _camera.m_surface[1] = _draw.m_material.m_metallic;
            _camera.m_surface[2] = _draw.m_material.m_roughness;

            const auto* _texture = _frame.m_textures[index];
            if (_texture && !shadow && !depthOnly)
            {
                const auto _set = _draw.m_material.m_filter == TextureFilter::Nearest ? _texture->m_nearest
                                  : _s.m_settings.m_anisotropy                        ? _texture->m_anisotropic
                                                                                      : _texture->m_linear;
                _cmd.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, *_s.m_meshLayout, 0, _set, {});
            }

            const auto _pipeline = shadow    ? *_s.m_lights.m_pipeline
                                 : depthOnly ? *_pipelines.m_depthOnly
                                             : surfaces.Select(_draw.m_material);
            if (const auto* _mesh = _frame.m_resolved[index])
            {
                const auto _buffer = *_mesh->m_storage.m_buffer;
                _s.BindAndDraw(_pipeline, *_s.m_meshLayout, _camera, _buffer, _buffer, _mesh->m_indexOffset,
                               _mesh->m_indexCount, batch ? *batch->m_commands.m_buffer : vk::Buffer{}, shadow);
            }
            else
            {
                const auto& _geometry = _frame.m_geometry[slot];
                _s.BindAndDraw(_pipeline, *_s.m_meshLayout, _camera, *_geometry.m_vertices.m_buffer,
                               *_geometry.m_indices.m_buffer, 0, ui4(_draw.m_indices.size()));
            }
        };

        const auto& _basePlan = trace ? RenderGraph::tracePlans[_s.m_glow != nullptr]
                                  : RenderGraph::Select(_meshCount != 0, _deferred, _s.m_multisample != nullptr,
                                                        _shadowSize != 0, _s.m_glow != nullptr);
        const auto _plan = _postCount ? RenderGraph::WithPost(_basePlan) : _basePlan;
        for (ui4 index = 0; index < _plan.m_count; ++index)
        {
            const auto& _step = _plan.m_steps[index];
            _s.Transition(_step);
            _bound = nullptr;
            switch (_step.m_pass)
            {
            case RenderGraph::Pass::PostProcess:
                _s.RunPost(post, _camera, _deferred, _steps);
#ifdef _DEBUG
                _s.m_timer.EndPass(_cmd, _step.m_pass);
#endif
                continue;
            case RenderGraph::Pass::PathTrace:
                if (_s.m_tracer.m_samples < trace->m_sampleLimit)
                {
                    _s.m_tracer.Trace(_cmd);
                }
                _s.SetViewport(_s.m_sceneExtent);
                _s.BeginScene(background, false, false);
                _s.m_tracer.Resolve(_cmd);
                break;
            case RenderGraph::Pass::ShadowMap:
            case RenderGraph::Pass::Scene:
            case RenderGraph::Pass::Geometry:
            {
                const bool _shadow = _step.m_pass == RenderGraph::Pass::ShadowMap;
                if (_shadow)
                {
                    _s.BeginShadow();
                }
                else
                {
                    _s.SetViewport(_s.m_sceneExtent);
                    _s.BeginScene(background, _meshCount != 0, _deferred);
                }

                if (_meshCount)
                {
                    _cmd.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, *_s.m_meshLayout, 1, _s.m_lights.m_set,
                                            {});
                }
                const auto& _list = _shadow ? _lists.m_shadow : _lists.m_opaque;
                const auto _submit = [&](bool depthOnly)
                {
                    for (const auto& item : _list)
                    {
                        const auto* _batch = item.m_batch == SIZE_MAX ? nullptr : &_instancing.m_batches[item.m_batch];
                        const size_t _geometry = scene.size() + overlays.size() + item.m_dynamic;
                        _drawMesh(item.m_index, _geometry, _batch, _shadow, _surfaces, depthOnly);
                    }
                };

                // NOTE: Keep depth and shading in one rendering scope, with identical vertex transforms and MSAA.
                if (!_shadow && _prepass)
                {
                    _submit(true);
                }
                _submit(false);
                break;
            }
            case RenderGraph::Pass::Lighting:
                _s.SetViewport(_s.m_sceneExtent);
                _s.LightScene();
                break;
            case RenderGraph::Pass::BloomHorizontal:
            case RenderGraph::Pass::BloomVertical:
                _s.Blur(_step.m_pass == RenderGraph::Pass::BloomHorizontal);
                break;
            case RenderGraph::Pass::Composite:
            {
                _s.SetViewport(_swap.m_extent);
                vk::RenderingAttachmentInfo _target;
                _target.imageLayout = attachment;
                _target.storeOp = vk::AttachmentStoreOp::eStore;
                _target.imageView = *_swap.m_views[_swap.m_index];
                _target.loadOp = vk::AttachmentLoadOp::eDontCare;
                _cmd.beginRendering({ {}, { { 0, 0 }, _swap.m_extent }, 1, 0, 1, &_target });
                if (_debug)
                {
                    // NOTE: Inspect raw channels without exposure, tone mapping or color grading.
                    _s.m_composite.Draw(_cmd, CompositeEffect::Copy, GraphicsSettings{});
                }
                else
                {
                    const bool _encode = trace && _s.m_outputFormat != vk::Format::eB8G8R8A8Srgb &&
                                         _s.m_outputFormat != vk::Format::eR8G8B8A8Srgb;
                    _s.m_composite.Draw(_cmd, effect, _s.m_settings, _encode);
                }

                for (size_t i = 0; i < overlays.size(); ++i)
                {
                    _s.Draw2D(*_s.m_overlay, scene.size() + i, overlays[i].m_vertices, overlays[i].m_indices);
                }
                if (_atlas)
                {
                    const Point2D _scale{ 2.f / _swap.m_extent.width, 2.f / _swap.m_extent.height };
                    _cmd.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, *_s.m_maskLayout, 0,
                                            _atlas->m_nearest, {});
                    _s.DrawIndexed(*_s.m_maskPipeline, _dynamicCount, masks->m_vertices, masks->m_indices,
                                   *_s.m_maskLayout, _scale);
                }

                break;
            }
            case RenderGraph::Pass::Present:
#ifdef _DEBUG
                _s.m_timer.EndPass(_cmd, _step.m_pass);
#endif
                continue;
            }

            // NOTE: Keep scene sprites in the pass that produces the final scene color.
            if (_step.m_writes & RenderGraph::SceneColor)
            {
                if (!_lists.m_transparent.empty())
                {
                    _cmd.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, *_s.m_meshLayout, 1, _s.m_lights.m_set,
                                            {});
                    for (const auto& item : _lists.m_transparent)
                    {
                        _drawMesh(item.m_index, scene.size() + overlays.size() + item.m_dynamic, nullptr, false,
                                  _pipelines.m_transparent);
                    }
                }

                const auto& _flat = _meshCount ? _pipelines.m_flatWithDepth : _pipelines.m_flat;
                for (size_t i = 0; i < scene.size(); ++i)
                {
                    _s.Draw2D(*_flat, i, scene[i].m_vertices, scene[i].m_indices);
                }
            }
            _cmd.endRendering();
#ifdef _DEBUG
            _s.m_timer.EndPass(_cmd, _step.m_pass);
#endif
        }

        _cmd.end();

        // NOTE: Reuse a presentation semaphore only after reacquiring its image.
        vk::PipelineStageFlags _wait = output;
        auto _signal = *_swap.m_ready[_swap.m_index];
        _s.m_device->resetFences(*_s.m_finished);
        _s.m_queue.submit(vk::SubmitInfo(1, &*_s.m_acquired, &_wait, 1, &_cmd, 1, &_signal), *_s.m_finished);
        if (trace && _s.m_tracer.m_samples < trace->m_sampleLimit)
        {
            _s.m_display.m_traceSamples = ++_s.m_tracer.m_samples;
        }
#ifdef _DEBUG
        _instancing.m_submitted = ui4(_frame.m_instances.size());
#endif
        if (_meshCount)
        {
            _s.m_lights.m_pendingFallback = false;
        }

        try
        {
            auto _result = _s.m_queue.presentKHR({ 1, &_signal, 1, &*_swap.m_chain, &_swap.m_index });
            if (_result == vk::Result::eSuboptimalKHR)
            {
                _swap.m_dirty = true;
            }
        }
        catch (const vk::OutOfDateKHRError&)
        {
            _swap.m_dirty = true;
            return false;
        }

        return true;
    }
}
