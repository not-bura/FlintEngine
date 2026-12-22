#include "Domain/Type.h"
#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Filesystem.h"
#include "Domain/Std/Math.h"
#include "Domain/Std/Memory.h"
#include "Domain/Std/Streams.h"
#include "Domain/Std/Text.h"
#include "Domain/Std/Thread.h"

#define NOMINMAX
#define VK_USE_PLATFORM_WIN32_KHR
#include <vulkan/vulkan.hpp>
#include "Domain/Version.h"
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
#ifndef FLINT_FLAT_ONLY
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

#endif
        struct PipelineStore
        {
            static constexpr ui4 maxBytes = 64u << 20;
            FlintStd::filesystem::path path;

            static ui4 Checksum(FlintStd::span<const ui1> data)
            {
                ui4 _hash = 2166136261u;
                for (auto byte : data)
                {
                    _hash = (_hash ^ byte) * 16777619u;
                }
                return _hash;
            }

            FlintEngine::List<ui1> Load(const vk::PhysicalDeviceProperties& properties)
            {
                wchar_t _root[32768];
                const auto _size = GetEnvironmentVariableW(L"LOCALAPPDATA", _root, 32768);
                if (!_size || _size >= 32768)
                {
                    return {};
                }

                auto _key = FlintStd::to_wstring(properties.vendorID) + L"-" + FlintStd::to_wstring(properties.deviceID) + L"-" +
                            FlintStd::to_wstring(properties.driverVersion);
                for (auto byte : properties.pipelineCacheUUID)
                {
                    _key += L"-" + FlintStd::to_wstring(byte);
                }
                path = FlintStd::filesystem::path(_root) / L"FlintEngine" / (_key + L".vkcache");
                FlintStd::ifstream _file(path, FlintStd::ios::binary | FlintStd::ios::ate);
                const FlintStd::streamoff _length = _file.tellg();
                if (_length < static_cast<FlintStd::streamoff>(sizeof(VkPipelineCacheHeaderVersionOne) + sizeof(ui4)) ||
                    _length > maxBytes + sizeof(ui4))
                {
                    return {};
                }

                _file.seekg(0);
                ui4 _checksum{};
                auto _data = FlintEngine::List<ui1>::WithSize(::size(_length) - sizeof(ui4));
                if (!_file.read(reinterpret_cast<char*>(&_checksum), sizeof(ui4)) ||
                    !_file.read(reinterpret_cast<char*>(_data.data()), _data.size()) || Checksum(_data) != _checksum)
                {
                    return {};
                }

                VkPipelineCacheHeaderVersionOne _header;
                FlintStd::memcpy(&_header, _data.data(), sizeof(_header));
                if (_header.headerSize != sizeof(_header) ||
                    _header.headerVersion != VK_PIPELINE_CACHE_HEADER_VERSION_ONE ||
                    _header.vendorID != properties.vendorID || _header.deviceID != properties.deviceID ||
                    FlintStd::memcmp(_header.pipelineCacheUUID, properties.pipelineCacheUUID.data(), VK_UUID_SIZE))
                {
                    return {};
                }
                return _data;
            }

            void Save(vk::Device device, vk::PipelineCache cache) const
            {
                ::size _size = 0;
                if (path.empty() || vkGetPipelineCacheData(device, cache, &_size, nullptr) != VK_SUCCESS || !_size ||
                    _size > maxBytes)
                {
                    return;
                }
                auto _data = FlintEngine::List<ui1>::WithSize(_size);
                if (vkGetPipelineCacheData(device, cache, &_size, _data.data()) != VK_SUCCESS)
                {
                    return;
                }

                _data.resize(_size);
                const auto _checksum = Checksum(_data);
                FlintStd::error_code _error;
                FlintStd::filesystem::create_directories(path.parent_path(), _error);
                auto _temp = path;
                _temp += L"." + FlintStd::to_wstring(GetCurrentProcessId()) + L".tmp";
                FlintStd::ofstream _file(_temp, FlintStd::ios::binary);
                _file.write(reinterpret_cast<const char*>(&_checksum), sizeof(ui4));
                _file.write(reinterpret_cast<const char*>(_data.data()), _size);
                _file.close();
                if (!_file || !MoveFileExW(_temp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING))
                {
                    FlintStd::filesystem::remove(_temp, _error);
                }
            }
        };

        struct CameraConstants
        {
            Matrix4x4 modelView;
            float projection[4];
            Color01 tint{ 1.f, 1.f, 1.f, 1.f };
            float surface[4]{};
            ui4 instanceStart = 0;
        };

        static_assert(sizeof(CameraConstants) == 116 && offsetof(CameraConstants, instanceStart) == 112 &&
                      offsetof(CameraConstants, surface) == 96 && offsetof(CameraConstants, tint) == 80 &&
                      offsetof(CameraConstants, projection) == 64);
        static_assert(sizeof(Vertex3D) == 48 && offsetof(Vertex3D, normal) == 36 && offsetof(Vertex3D, u) == 28 && offsetof(Vertex3D, color) == 12);
        static_assert(FlintStd::is_trivially_copyable_v<Vertex3D> && FlintStd::is_standard_layout_v<Vertex3D>);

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
            throw FlintStd::invalid_argument("Unknown color target format");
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

        static_assert(sizeof(Vertex2D) == 24 && offsetof(Vertex2D, color) == 8);
        static_assert(offsetof(MaskVertex, color) == offsetof(Vertex2D, color));
        static_assert(FlintStd::is_trivially_copyable_v<Vertex2D> && FlintStd::is_standard_layout_v<Vertex2D>);

        struct StaticMesh
        {
            vk::DeviceSize indexOffset;
            ui4 indexCount;
            Vulkan::Bounds bounds;
            Buffer storage;
            FlintStd::unique_ptr<Buffer> staging;

            StaticMesh(vk::PhysicalDevice gpu, vk::Device device, FlintStd::span<const Vertex3D> vertices,
                       FlintStd::span<const ui4> indices)
                : indexOffset(vertices.size_bytes())
                , indexCount(static_cast<ui4>(indices.size()))
                , bounds(vertices)
                , storage(gpu, device, vertices.size_bytes() + indices.size_bytes(),
                            vk::BufferUsageFlagBits::eTransferDst | vk::BufferUsageFlagBits::eVertexBuffer |
                                vk::BufferUsageFlagBits::eIndexBuffer,
                            vk::MemoryPropertyFlagBits::eDeviceLocal)
            {
                // NOTE: Both regions are four-byte aligned and share one transfer.
                const auto _bytes = vertices.size_bytes() + indices.size_bytes();
                staging = FlintStd::make_unique<Buffer>(gpu, device, _bytes, vk::BufferUsageFlagBits::eTransferSrc,
                                                     vk::MemoryPropertyFlagBits::eHostVisible |
                                                         vk::MemoryPropertyFlagBits::eHostCoherent);
                auto* _mapped = static_cast<ui1*>(device.mapMemory(*staging->memory, 0, _bytes));
                FlintStd::memcpy(_mapped, vertices.data(), vertices.size_bytes());
                FlintStd::memcpy(_mapped + indexOffset, indices.data(), indices.size_bytes());
                device.unmapMemory(*staging->memory);
            }

            void Upload(vk::CommandBuffer cmd)
            {
                const vk::BufferCopy _copy(0, 0, indexOffset + indexCount * sizeof(ui4));
                cmd.copyBuffer(*staging->buffer, *storage.buffer, _copy);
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
            vk::UniqueDeviceMemory memory;
            vk::UniqueImage image;
            vk::UniqueImageView view;

            Image2D(vk::PhysicalDevice gpu, vk::Device device, vk::Extent2D extent, vk::Format format,
                    vk::ImageUsageFlags usage, vk::ImageSubresourceRange subresources,
                    vk::SampleCountFlagBits samples = vk::SampleCountFlagBits::e1)
            {
                image = device.createImageUnique({ {},
                                                     vk::ImageType::e2D,
                                                     format,
                                                     { extent.width, extent.height, 1 },
                                                     subresources.levelCount,
                                                     1,
                                                     samples,
                                                     vk::ImageTiling::eOptimal,
                                                     usage });

                const auto _req = device.getImageMemoryRequirements(*image);
                const auto _type = FindMemory(gpu, _req, vk::MemoryPropertyFlagBits::eDeviceLocal);
                memory = device.allocateMemoryUnique({ _req.size, _type });
                device.bindImageMemory(*image, *memory, 0);
                view =
                    device.createImageViewUnique({ {}, *image, vk::ImageViewType::e2D, format, {}, subresources });
            }
        };

        struct PathTracer
        {
            using Parameters = FlintEngine::Array<ui4, 28>;
            FlintStd::shared_ptr<const FlintEngine::List<ui4>> kernel;
            ui4 sampleWord = 0;
            vk::UniqueDescriptorSetLayout setLayout;
            vk::UniqueDescriptorPool pool;
            vk::DescriptorSet set;
            vk::UniquePipelineLayout layout;
            vk::UniquePipeline compute;
            vk::UniquePipeline resolve;
            FlintStd::unique_ptr<Image2D> history;
            Parameters previous{};
            vk::Extent2D extent;
            ui4 samples = 0;

#ifndef FLINT_FLAT_ONLY
            void Warmup(vk::Device device, vk::PipelineCache cache, const FlintStd::shared_ptr<const FlintEngine::List<ui4>>& code)
            {
                constexpr auto _compute = vk::ShaderStageFlagBits::eCompute;
                constexpr auto _storage = vk::DescriptorType::eStorageImage;
                vk::DescriptorSetLayoutBinding _binding(0, _storage, 1, _compute | fragment);
                setLayout = device.createDescriptorSetLayoutUnique({ {}, 1, &_binding });
                vk::DescriptorPoolSize _size(_storage, 1);
                pool = device.createDescriptorPoolUnique({ {}, 1, 1, &_size });
                set = device.allocateDescriptorSets({ *pool, 1, &*setLayout }).front();

                vk::PushConstantRange _push(_compute, 0, sizeof(Parameters));
                layout = device.createPipelineLayoutUnique({ {}, 1, &*setLayout, 1, &_push });
                kernel = code;
                auto _module = device.createShaderModuleUnique({ {}, code->size() * sizeof(ui4), code->data() });
                vk::PipelineShaderStageCreateInfo _stage({}, _compute, *_module, "main");
                compute = device.createComputePipelineUnique(cache, { {}, _stage, *layout }).value;
            }

#endif
            void Prepare(vk::PhysicalDevice gpu, vk::Device device, vk::Extent2D imageExtent, const TraceScene* scene)
            {
                if (!scene)
                {
                    history.reset();
                    samples = 0;
                    return;
                }

                if (!history || extent != imageExtent)
                {
                    history = FlintStd::make_unique<Image2D>(gpu, device, imageExtent, vk::Format::eR32G32B32A32Sfloat,
                                                          vk::ImageUsageFlagBits::eStorage, range);
                    extent = imageExtent;
                    samples = 0;
                    vk::DescriptorImageInfo _image({}, *history->view, vk::ImageLayout::eGeneral);
                    vk::WriteDescriptorSet _write(set, 0, 0, 1, vk::DescriptorType::eStorageImage, &_image);
                    device.updateDescriptorSets(_write, {});
                }

                const auto& _next = scene->parameters;
                if (sampleWord != scene->sampleWord)
                {
                    sampleWord = scene->sampleWord;
                    samples = 0;
                }
                // NOTE: Exposure and grading are applied after accumulation.
                if (_next != previous || samples > scene->sampleLimit)
                {
                    previous = _next;
                    samples = 0;
                }
            }

            void Trace(vk::CommandBuffer cmd)
            {
                using Stage = vk::PipelineStageFlagBits;
                using Access = vk::AccessFlagBits;
                constexpr auto _general = vk::ImageLayout::eGeneral;
                constexpr auto _ignored = VK_QUEUE_FAMILY_IGNORED;
                vk::ImageMemoryBarrier _write({}, Access::eShaderWrite | Access::eShaderRead,
                                              samples ? _general : vk::ImageLayout::eUndefined, _general, _ignored,
                                              _ignored, *history->image, range);
                if (samples)
                {
                    _write.srcAccessMask = Access::eShaderWrite | Access::eShaderRead;
                }
                cmd.pipelineBarrier(Stage::eComputeShader | Stage::eFragmentShader, Stage::eComputeShader, {}, {}, {},
                                    _write);

                auto _params = previous;
                _params[sampleWord] = samples;
                cmd.bindPipeline(vk::PipelineBindPoint::eCompute, *compute);
                cmd.bindDescriptorSets(vk::PipelineBindPoint::eCompute, *layout, 0, set, {});
                cmd.pushConstants(*layout, vk::ShaderStageFlagBits::eCompute, 0, sizeof(_params), &_params);
                cmd.dispatch((extent.width + 7) / 8, (extent.height + 7) / 8, 1);

                vk::ImageMemoryBarrier _read(Access::eShaderWrite, Access::eShaderRead, _general, _general, _ignored,
                                             _ignored, *history->image, range);
                cmd.pipelineBarrier(Stage::eComputeShader, Stage::eFragmentShader, {}, {}, {}, _read);
            }

            void Resolve(vk::CommandBuffer cmd) const
            {
                cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, *resolve);
                cmd.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, *layout, 0, set, {});
                cmd.draw(3, 1, 0, 0);
            }
        };

        struct TextureBindings
        {
            vk::UniqueDescriptorSetLayout layout;
            vk::UniqueSampler nearest;
            vk::UniqueSampler linear;

            vk::UniqueSampler anisotropic;
            bool mipmaps = false;
            float maxAnisotropy = 1.f;

            TextureBindings(vk::PhysicalDevice gpu, vk::Device device)
            {
                vk::DescriptorSetLayoutBinding _binding(0, textureBinding, 1, fragment);
                layout = device.createDescriptorSetLayoutUnique({ {}, 1, &_binding });

                vk::SamplerCreateInfo _info;
                _info.addressModeU = _info.addressModeV = vk::SamplerAddressMode::eClampToEdge;
                constexpr auto _required = vk::FormatFeatureFlagBits::eBlitSrc | vk::FormatFeatureFlagBits::eBlitDst |
                                           vk::FormatFeatureFlagBits::eSampledImageFilterLinear;
                const auto _features = gpu.getFormatProperties(vk::Format::eR8G8B8A8Unorm).optimalTilingFeatures;
                mipmaps = (_features & _required) == _required;
                _info.maxLod = VK_LOD_CLAMP_NONE;
                nearest = device.createSamplerUnique(_info);
                _info.magFilter = _info.minFilter = vk::Filter::eLinear;
                _info.mipmapMode = vk::SamplerMipmapMode::eLinear;
                linear = device.createSamplerUnique(_info);
                if (gpu.getFeatures().samplerAnisotropy)
                {
                    maxAnisotropy = FlintStd::min(8.f, gpu.getProperties().limits.maxSamplerAnisotropy);
                    _info.anisotropyEnable = true;
                    _info.maxAnisotropy = maxAnisotropy;
                    anisotropic = device.createSamplerUnique(_info);
                }
            }
        };

        struct Texture
        {
            vk::Extent3D extent;
            vk::ImageSubresourceRange range;
            Image2D image;
            FlintStd::unique_ptr<Buffer> staging;
            vk::UniqueDescriptorPool pool;
            vk::DescriptorSet nearest;
            vk::DescriptorSet linear;
            vk::DescriptorSet anisotropic;

            Texture(vk::PhysicalDevice gpu, vk::Device device, const TextureBindings& bindings, ui4 width, ui4 height,
                    FlintStd::span<const Color32> pixels)
                : extent(width, height, 1)
                , range(vk::ImageAspectFlagBits::eColor, 0,
                          TextureFootprint(width, height, bindings.mipmaps).levels, 0, 1)
                , image(gpu, device, { width, height }, vk::Format::eR8G8B8A8Unorm,
                          vk::ImageUsageFlagBits::eTransferDst | vk::ImageUsageFlagBits::eSampled |
                              (range.levelCount > 1 ? vk::ImageUsageFlagBits::eTransferSrc : vk::ImageUsageFlags{}),
                          range)
            {
                const auto _bytes = pixels.size_bytes();
                staging = FlintStd::make_unique<Buffer>(gpu, device, _bytes, vk::BufferUsageFlagBits::eTransferSrc,
                                                     vk::MemoryPropertyFlagBits::eHostVisible |
                                                         vk::MemoryPropertyFlagBits::eHostCoherent);
                auto* _mapped = device.mapMemory(*staging->memory, 0, _bytes);
                FlintStd::memcpy(_mapped, pixels.data(), _bytes);
                device.unmapMemory(*staging->memory);

                // NOTE: Immutable sets let adjacent draws sample the same image with different filters.
                const ui4 _count = bindings.anisotropic ? 3u : 2u;
                vk::DescriptorPoolSize _size(textureBinding, _count);
                pool = device.createDescriptorPoolUnique({ {}, _count, 1, &_size });
                const vk::DescriptorSetLayout _layouts[]{ *bindings.layout, *bindings.layout, *bindings.layout };
                const auto _sets = device.allocateDescriptorSets({ *pool, _count, _layouts });
                nearest = _sets[0];
                linear = _sets[1];
                anisotropic = bindings.anisotropic ? _sets[2] : linear;
                const vk::Sampler _samplers[]{ *bindings.nearest, *bindings.linear, bindings.anisotropic.get() };
                vk::DescriptorImageInfo _images[3];
                vk::WriteDescriptorSet _writes[3];
                for (ui4 i = 0; i < _count; ++i)
                {
                    _images[i] = vk::DescriptorImageInfo(_samplers[i], *image.view, sampled);
                    _writes[i] = vk::WriteDescriptorSet(_sets[i], 0, 0, 1, textureBinding, &_images[i]);
                }
                device.updateDescriptorSets(vk::ArrayProxy<const vk::WriteDescriptorSet>(_count, _writes), {});
            }

            void Upload(vk::CommandBuffer cmd) const
            {
                constexpr auto _transfer = vk::ImageLayout::eTransferDstOptimal;
                const vk::ImageMemoryBarrier _begin({}, vk::AccessFlagBits::eTransferWrite, vk::ImageLayout::eUndefined,
                                                    _transfer, VK_QUEUE_FAMILY_IGNORED, VK_QUEUE_FAMILY_IGNORED,
                                                    *image.image, range);
                cmd.pipelineBarrier(vk::PipelineStageFlagBits::eTopOfPipe, vk::PipelineStageFlagBits::eTransfer, {}, {},
                                    {}, _begin);

                const vk::BufferImageCopy _region(0, 0, 0, { vk::ImageAspectFlagBits::eColor, 0, 0, 1 }, {}, extent);
                cmd.copyBufferToImage(*staging->buffer, *image.image, _transfer, _region);

                // NOTE: Generate lower levels on the GPU. Only level zero crosses the upload buffer.
                using Stage = vk::PipelineStageFlagBits;
                using Access = vk::AccessFlagBits;
                constexpr auto _source = vk::ImageLayout::eTransferSrcOptimal;
                constexpr auto _ignored = VK_QUEUE_FAMILY_IGNORED;
                auto _level = range;
                vk::Offset3D _size(si4(extent.width), si4(extent.height), 1);
                for (ui4 i = 1; i < range.levelCount; ++i)
                {
                    _level.baseMipLevel = i - 1;
                    vk::ImageMemoryBarrier _read(Access::eTransferWrite, Access::eTransferRead, _transfer, _source,
                                                 _ignored, _ignored, *image.image, _level);
                    cmd.pipelineBarrier(Stage::eTransfer, Stage::eTransfer, {}, {}, {}, _read);

                    const vk::Offset3D _next(FlintStd::max(1, _size.x / 2), FlintStd::max(1, _size.y / 2), 1);
                    vk::ImageBlit _blit;
                    _blit.srcSubresource = vk::ImageSubresourceLayers(vk::ImageAspectFlagBits::eColor, i - 1, 0, 1);
                    _blit.dstSubresource = vk::ImageSubresourceLayers(vk::ImageAspectFlagBits::eColor, i, 0, 1);
                    _blit.srcOffsets[1] = _size;
                    _blit.dstOffsets[1] = _next;
                    cmd.blitImage(*image.image, _source, *image.image, _transfer, _blit, vk::Filter::eLinear);
                    _size = _next;
                }

                _level.baseMipLevel = range.levelCount - 1;
                vk::ImageMemoryBarrier _ready[2];
                _ready[0] = vk::ImageMemoryBarrier(Access::eTransferWrite, Access::eShaderRead, _transfer, sampled,
                                                   _ignored, _ignored, *image.image, _level);
                if (range.levelCount > 1)
                {
                    _level.baseMipLevel = 0;
                    _level.levelCount = range.levelCount - 1;
                    _ready[1] =
                        vk::ImageMemoryBarrier(Access::eTransferRead | Access::eTransferWrite, Access::eShaderRead,
                                               _source, sampled, _ignored, _ignored, *image.image, _level);
                }
                cmd.pipelineBarrier(
                    Stage::eTransfer, Stage::eFragmentShader, {}, {}, {},
                    vk::ArrayProxy<const vk::ImageMemoryBarrier>(range.levelCount > 1 ? 2u : 1u, _ready));
            }
        };

        struct LightData
        {
            Lighting lights;
            ui4 resolution;
            ui4 debugView;
            float farPlane;
            float projection[4];
            float studio[4];
        };

        static_assert(sizeof(PointLight) == 32 && offsetof(Lighting, count) == 288 &&
                      offsetof(LightData, resolution) == 292 && offsetof(LightData, debugView) == 296 &&
                      offsetof(LightData, projection) == 304 && offsetof(LightData, studio) == 320);

        struct LightBindings
        {
            UploadBuffer buffer;
            FlintStd::unique_ptr<Image2D> shadow;
            bool pendingFallback = false;
            vk::Extent2D extent;
            vk::UniqueDescriptorSetLayout layout;
            vk::UniqueDescriptorPool pool;
            vk::DescriptorSet set;
            vk::UniquePipeline pipeline;

            explicit LightBindings(vk::Device device)
            {
                constexpr auto _uniform = vk::DescriptorType::eUniformBuffer;
                vk::DescriptorSetLayoutBinding _bindings[]{ { 0, _uniform, 1,
                                                              vertex | fragment | vk::ShaderStageFlagBits::eCompute },
                                                            { 1, textureBinding, 1, fragment } };
                layout = device.createDescriptorSetLayoutUnique({ {}, 2, _bindings });
                vk::DescriptorPoolSize _sizes[]{ { _uniform, 1 }, { textureBinding, 1 } };
                pool = device.createDescriptorPoolUnique({ {}, 1, 2, _sizes });
                set = device.allocateDescriptorSets({ *pool, 1, &*layout }).front();
            }

            void Update(vk::PhysicalDevice gpu, vk::Device device, vk::Format format, vk::Sampler sampler,
                        const LightData& data)
            {
                buffer.Upload(gpu, device, FlintStd::span<const LightData>(&data, 1),
                                vk::BufferUsageFlagBits::eUniformBuffer);
                // NOTE: Disabled shadows still require a valid sampler binding.
                const ui4 _size = FlintStd::max(1u, data.resolution);
                if (shadow && extent.width == _size)
                {
                    return;
                }

                const vk::Extent2D _extent(_size, _size);
                shadow = FlintStd::make_unique<Image2D>(
                    gpu, device, _extent, format,
                    vk::ImageUsageFlagBits::eDepthStencilAttachment | vk::ImageUsageFlagBits::eSampled, depthRange);
                extent = _extent;
                pendingFallback = !data.resolution;
                vk::DescriptorBufferInfo _info(*buffer.buffer, 0, sizeof(LightData));
                vk::DescriptorImageInfo _image(sampler, *shadow->view, sampled);
                const vk::WriteDescriptorSet _writes[]{ { set, 0, 0, 1, vk::DescriptorType::eUniformBuffer, nullptr,
                                                          &_info },
                                                        { set, 1, 0, 1, textureBinding, &_image } };
                device.updateDescriptorSets(_writes, {});
            }
        };

        struct FullscreenPass
        {
            struct Parameters
            {
                float brightness;
                float contrast;
                float saturation;
                float exposure;
                float bloomStrength;
                ToneMapping toneMapping;
                ui4 encodeSRGB;
            };

            vk::UniqueSampler nearest;
            vk::UniqueSampler linear;
            vk::UniqueDescriptorSetLayout setLayout;
            vk::UniqueDescriptorPool pool;
            vk::DescriptorSet set;
            vk::UniquePipelineLayout layout;
            vk::UniquePipeline pipeline;

            explicit FullscreenPass(vk::Device device, ui4 inputs, vk::DescriptorSetLayout lights = {})
            {
                vk::SamplerCreateInfo _sampler;
                _sampler.addressModeU = _sampler.addressModeV = vk::SamplerAddressMode::eClampToEdge;
                nearest = device.createSamplerUnique(_sampler);
                _sampler.minFilter = _sampler.magFilter = vk::Filter::eLinear;
                linear = device.createSamplerUnique(_sampler);

                vk::DescriptorSetLayoutBinding _bindings[]{ { 0, textureBinding, 1, fragment },
                                                            { 1, textureBinding, 1, fragment },
                                                            { 2, textureBinding, 1, fragment } };
                setLayout = device.createDescriptorSetLayoutUnique({ {}, inputs, _bindings });
                vk::DescriptorPoolSize _size(textureBinding, inputs);
                pool = device.createDescriptorPoolUnique({ {}, 1, 1, &_size });
                set = device.allocateDescriptorSets({ *pool, 1, &*setLayout }).front();

                vk::PushConstantRange _settings(fragment, 0, sizeof(Parameters));
                const vk::DescriptorSetLayout _layouts[]{ *setLayout, lights };
                layout =
                    device.createPipelineLayoutUnique({ {}, lights ? 2u : 1u, _layouts, lights ? 0u : 1u, &_settings });
            }

            void SetSource(vk::Device device, vk::ImageView view, ScaleFilter filter, ui4 binding = 0)
            {
                const auto _sampler = filter == ScaleFilter::Linear ? *linear : *nearest;
                vk::DescriptorImageInfo _image(_sampler, view, sampled);
                vk::WriteDescriptorSet _write(set, binding, 0, 1, textureBinding, &_image);
                device.updateDescriptorSets(_write, {});
            }

            void Draw(vk::CommandBuffer cmd, CompositeEffect effect, const GraphicsSettings& settings,
                      bool encode = false) const
            {
                const Parameters _params{ settings.brightness,
                                          settings.contrast,
                                          effect == CompositeEffect::Grayscale ? 0.f : settings.saturation,
                                          FlintStd::exp2(settings.exposureEV),
                                          settings.bloomStrength,
                                          settings.toneMapping,
                                          ui4(encode) };
                cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, *pipeline);
                cmd.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, *layout, 0, set, {});
                cmd.pushConstants(*layout, fragment, 0, sizeof(_params), &_params);
                cmd.draw(3, 1, 0, 0);
            }
        };
    }

    struct VulkanDevice
    {
        HWND window;
        vk::UniqueInstance instance;
        vk::UniqueSurfaceKHR surface;
        vk::PhysicalDevice gpu;
        vk::UniqueDevice device;
        vk::Queue queue;
        ui4 family = 0;

        explicit VulkanDevice(HWND hwnd)
            : window(hwnd)
        {
            static_assert(EngineVersion.Major() < 128 && EngineVersion.Minor() < 1024 && EngineVersion.Patch() < 4096);
            constexpr ui4 _version = VK_MAKE_API_VERSION(0, EngineVersion.Major(), EngineVersion.Minor(), EngineVersion.Patch());
            vk::ApplicationInfo _app("FlintEngine", _version, "FlintEngine", _version, VK_API_VERSION_1_3);
            const char* _extensions[] = { VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_WIN32_SURFACE_EXTENSION_NAME };
            instance = vk::createInstanceUnique({ {}, &_app, 0, nullptr, 2, _extensions });
            surface = instance->createWin32SurfaceKHRUnique({ {}, GetModuleHandle(nullptr), window });

            for (auto candidate : instance->enumeratePhysicalDevices())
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
                        !candidate.getSurfaceSupportKHR(i, *surface))
                    {
                        continue;
                    }

                    gpu = candidate;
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
                    device = gpu.createDeviceUnique(_info);
                    queue = device->getQueue(i, 0);
                    family = i;
                    return;
                }
            }
            throw FlintStd::runtime_error("Vulkan 1.3 with dynamic rendering and presentation is required.");
        }
    };

    struct RenderContext::State : VulkanDevice
    {
        TextureBindings bindings;
        LightBindings lights;
        Vulkan::InstancePipeline instancing;
        FlintStd::unordered_map<InstanceHandle, FlintStd::unique_ptr<Vulkan::InstanceData>> instances;
        FlintStd::unordered_map<TextureHandle, FlintStd::unique_ptr<Texture>> textures;
        FlintStd::unordered_map<MeshHandle, FlintStd::unique_ptr<StaticMesh>> meshes;

        struct FrameCommands
        {
            struct Geometry
            {
                UploadBuffer vertices;
                UploadBuffer indices;
            };

            RendererLists lists;
            FlintEngine::List<Geometry> geometry;
            FlintEngine::List<StaticMesh*> resolved;
            FlintEngine::List<Vulkan::InstanceData*> instances;
            FlintEngine::List<FlintStd::unique_ptr<Vulkan::InstanceData>> retiredInstances;
            FlintEngine::List<Texture*> textures;
            FlintEngine::List<FlintStd::unique_ptr<Texture>> retiredTextures;
            FlintEngine::List<FlintStd::unique_ptr<Buffer>> transfers;
            FlintEngine::List<FlintStd::unique_ptr<StaticMesh>> retired;
            vk::UniqueCommandPool pool;
            vk::CommandBuffer cmd;
        } commands;
        vk::UniquePipelineLayout layout;
        vk::UniquePipeline overlay;
        vk::UniquePipelineLayout maskLayout;
        vk::UniquePipeline maskPipeline;
        vk::UniquePipelineLayout meshLayout;
        struct SurfacePipelines
        {
            vk::UniquePipeline solid;
            vk::UniquePipeline textured;

            vk::Pipeline Select(const Material& material) const
            {
                return material.texture == TextureHandle::None ? *solid : *textured;
            }
        };

        struct ScenePipelines
        {
            SurfacePipelines forward;
            SurfacePipelines equal;
            vk::UniquePipeline depthOnly;
            SurfacePipelines transparent;
            vk::UniquePipeline flat;
            vk::UniquePipeline flatWithDepth;
        };

        // NOTE: Index by log2(samples) so toggling quality reuses compiled pipelines.
        FlintEngine::Array<ScenePipelines, 4> variants;
        FlintStd::unique_ptr<Image2D> multisample;
        vk::SampleCountFlagBits samples = vk::SampleCountFlagBits::e1;
        FlintStd::unique_ptr<Image2D> depth;
        vk::Format depthFormat = vk::Format::eUndefined;
        GraphicsSettings settings;
        DisplayInfo display;
        vk::Extent2D sceneExtent;
        vk::Extent2D maxSceneExtent;
        vk::Format outputFormat = vk::Format::eUndefined;
        ScaleFilter boundFilter = ScaleFilter::Linear;
        PipelineStore store;
        vk::UniquePipelineCache cache;
        FlintStd::unique_ptr<Image2D> scene;
        FlintStd::unique_ptr<Image2D> scratch;
        FlintStd::unique_ptr<FullscreenPass> postInputs[2];
        vk::UniquePipelineLayout postLayout;
        Vulkan::GraphCompute compute;
        bool storageScratch = false;
        struct PostPipeline
        {
            TargetFormat format;
            bool compute;
            vk::UniquePipeline pipeline;
        };

        FlintStd::unordered_map<PostShader, PostPipeline> postShaders;
        struct GraphSlot
        {
            vk::Extent2D extent;
            TargetFormat format = TargetFormat::RGBA16Float;
            FlintStd::unique_ptr<Image2D> target;
            FlintStd::unique_ptr<FullscreenPass> inputs;
            Vulkan::GraphCompute::Bindings bindings;
            bool compute = false;
        };

        FlintEngine::List<GraphSlot> graphSlots;
        bool useScratch = false;
        PathTracer tracer;
        FullscreenPass composite;
        FullscreenPass horizontal;
        FullscreenPass vertical;
        vk::Extent2D bloomExtent;
        FlintStd::unique_ptr<Image2D> bright;
        FlintStd::unique_ptr<Image2D> glow;
        FullscreenPass lighting;
        FlintEngine::Array<FlintStd::unique_ptr<Image2D>, 2> gbuffer;
        SurfacePipelines deferred;

        struct Swapchain
        {
            vk::UniqueSwapchainKHR chain;
            FlintEngine::List<vk::Image> images;
            FlintEngine::List<vk::UniqueImageView> views;
            FlintEngine::List<vk::UniqueSemaphore> ready;
            vk::Extent2D extent;
            ui4 index = 0;
            bool dirty = true;
        } swapchain;
        vk::UniqueSemaphore acquired;
        vk::UniqueFence finished;
#ifdef _DEBUG
        Vulkan::FrameTimer timer;
#endif

        explicit State(HWND hwnd)
            : VulkanDevice(hwnd)
            , bindings(gpu, *device)
            , lights(*device)
            , composite(*device, 2)
            , horizontal(*device, 1)
            , vertical(*device, 1)
            , lighting(*device, 3, *lights.layout)
        {
            const auto _data = store.Load(gpu.getProperties());
            if (!_data.empty())
            {
                try
                {
                    cache = device->createPipelineCacheUnique({ {}, _data.size(), _data.data() });
#ifdef _DEBUG
                    display.cacheBytes = ui4(_data.size());
#endif
                }
                catch (const vk::SystemError&)
                {
                    // NOTE: A rejected driver cache must not prevent startup.
                }
            }
            if (!cache)
            {
                cache = device->createPipelineCacheUnique(vk::PipelineCacheCreateInfo{});
            }
            const auto _limits = gpu.getProperties().limits;
            display.mipmaps = bindings.mipmaps;
            display.maxAnisotropy = bindings.maxAnisotropy;
            QuerySampleCounts(_limits);
            maxSceneExtent.width = FlintStd::min(
                { _limits.maxImageDimension2D, _limits.maxFramebufferWidth, _limits.maxViewportDimensions[0] });
            maxSceneExtent.height = FlintStd::min(
                { _limits.maxImageDimension2D, _limits.maxFramebufferHeight, _limits.maxViewportDimensions[1] });

            commands.pool = device->createCommandPoolUnique({ {}, family });
            commands.cmd =
                device->allocateCommandBuffers({ *commands.pool, vk::CommandBufferLevel::ePrimary, 1 }).front();
            vk::PushConstantRange _constants(vertex, 0, sizeof(Point2D));
            layout = device->createPipelineLayoutUnique({ {}, 0, nullptr, 1, &_constants });
            maskLayout = device->createPipelineLayoutUnique({ {}, 1, &*bindings.layout, 1, &_constants });
            acquired = device->createSemaphoreUnique({});
            finished = device->createFenceUnique({ vk::FenceCreateFlagBits::eSignaled });
#ifdef _DEBUG
            timer.Initialize(gpu, *device, family);
#endif
            Warmup();
        }

        ~State()
        {
            vkDeviceWaitIdle(*device);
        }

        void QuerySampleCounts(const vk::PhysicalDeviceLimits& limits)
        {
            using Feature = vk::FormatFeatureFlagBits;
            constexpr auto _hdr = Feature::eColorAttachment | Feature::eColorAttachmentBlend | Feature::eSampledImage |
                                  Feature::eSampledImageFilterLinear;
            if ((gpu.getFormatProperties(sceneFormat).optimalTilingFeatures & _hdr) != _hdr)
            {
                throw FlintStd::runtime_error("RGBA16F scene rendering requires blending and linear filtering");
            }

            const auto _color =
                gpu.getImageFormatProperties(sceneFormat, vk::ImageType::e2D, vk::ImageTiling::eOptimal,
                                               vk::ImageUsageFlagBits::eColorAttachment, {});
            auto _supported = _color.sampleCounts & limits.framebufferColorSampleCounts;

            for (auto format : { vk::Format::eD32Sfloat, vk::Format::eD16Unorm })
            {
                const auto _required =
                    vk::FormatFeatureFlagBits::eDepthStencilAttachment | vk::FormatFeatureFlagBits::eSampledImage;
                if ((gpu.getFormatProperties(format).optimalTilingFeatures & _required) == _required)
                {
                    depthFormat = format;
                    const auto _depth =
                        gpu.getImageFormatProperties(format, vk::ImageType::e2D, vk::ImageTiling::eOptimal,
                                                       vk::ImageUsageFlagBits::eDepthStencilAttachment, {});
                    _supported &= _depth.sampleCounts & limits.framebufferDepthSampleCounts;
                    break;
                }
            }

            display.supportedSampleMask = static_cast<ui4>(_supported) & 0xfu;
        }

#ifndef FLINT_FLAT_ONLY
        SurfacePipelines CreateSurfacePipelines(PipelineKind kind, vk::SampleCountFlagBits sampleCount)
        {
            using Code = FlintStd::span<const ui4>;
            const bool _geometry = kind == PipelineKind::Geometry;
            const Code _solid = _geometry ? Code(geometryFragment) : Code(opaqueFragment);
            const Code _textured = _geometry ? Code(geometryTextureFragment) : Code(meshFragment);

            SurfacePipelines _result;
            _result.solid =
                CreatePipeline(sceneFormat, *meshLayout, meshCode, _solid, kind, sampleCount, depthFormat);
            _result.textured =
                CreatePipeline(sceneFormat, *meshLayout, meshCode, _textured, kind, sampleCount, depthFormat);
            return _result;
        }

#endif
#ifndef FLINT_FLAT_ONLY
        void PrepareTrace(const TraceScene& scene)
        {
            if (tracer.resolve && tracer.kernel == scene.kernel)
            {
                return;
            }
            tracer = {};
            static constexpr ui4 _resolve[] =
#include "resolve.frag.inc"
                ;
            tracer.Warmup(*device, *cache, scene.kernel);
#ifdef _DEBUG
            ++display.pipelineCount;
#endif
            tracer.resolve =
                CreatePipeline(sceneFormat, *tracer.layout, compositeVertex, _resolve, PipelineKind::Composite);
        }
#endif
        void Warmup()
        {
            horizontal.pipeline = CreatePipeline(sceneFormat, *horizontal.layout, compositeVertex,
                                                     bloomFragment, PipelineKind::Composite);
#ifndef FLINT_FLAT_ONLY
            const bool _depth = depthFormat != vk::Format::eUndefined;
            if (_depth)
            {
                instancing.Warmup(gpu, *device, *lights.layout, *cache);
#ifdef _DEBUG
                ++display.pipelineCount;
#endif
                vk::PushConstantRange _constants(vertex, 0, sizeof(CameraConstants));
                const vk::DescriptorSetLayout _layouts[]{ *bindings.layout, *lights.layout,
                                                          *instancing.layout };
                meshLayout = device->createPipelineLayoutUnique({ {}, 3, _layouts, 1, &_constants });
                lights.pipeline = CreatePipeline(sceneFormat, *meshLayout, shadowCode, {}, PipelineKind::Shadow,
                                                     vk::SampleCountFlagBits::e1, depthFormat);
                deferred = CreateSurfacePipelines(PipelineKind::Geometry, vk::SampleCountFlagBits::e1);
                lighting.pipeline =
                    CreatePipeline(sceneFormat, *lighting.layout, compositeVertex, lightingFragment,
                                   PipelineKind::Composite, vk::SampleCountFlagBits::e1, depthFormat);
            }

#endif
            for (ui4 count = 1; count <= 8; count *= 2)
            {
                if (!(display.supportedSampleMask & count))
                {
                    continue;
                }

                auto& _variant = variants[FlintStd::countr_zero(count)];
                const auto _samples = static_cast<vk::SampleCountFlagBits>(count);
                _variant.flat =
                    CreatePipeline(sceneFormat, *layout, vertexCode, fragmentCode, PipelineKind::Flat, _samples);
#ifndef FLINT_FLAT_ONLY
                if (_depth)
                {
                    _variant.flatWithDepth = CreatePipeline(sceneFormat, *layout, vertexCode, fragmentCode,
                                                              PipelineKind::Flat, _samples, depthFormat);
                    _variant.forward = CreateSurfacePipelines(PipelineKind::Opaque, _samples);
                    _variant.equal = CreateSurfacePipelines(PipelineKind::ForwardEqual, _samples);
                    _variant.depthOnly = CreatePipeline(sceneFormat, *meshLayout, meshCode, {},
                                                          PipelineKind::ForwardDepth, _samples, depthFormat);
                    _variant.transparent = CreateSurfacePipelines(PipelineKind::Transparent, _samples);
                }
#endif
            }
        }

        void PrepareGeometry(bool useDeferred)
        {
            if (!meshLayout)
            {
                throw FlintStd::runtime_error("No supported depth format");
            }

            if (!depth)
            {
                depth = FlintStd::make_unique<Image2D>(gpu, *device, sceneExtent, depthFormat,
                                                    vk::ImageUsageFlagBits::eDepthStencilAttachment |
                                                        (samples == vk::SampleCountFlagBits::e1
                                                             ? vk::ImageUsageFlagBits::eSampled
                                                             : vk::ImageUsageFlags{}),
                                                    depthRange, samples);
            }

            if (useDeferred && !gbuffer[1])
            {
                vk::DescriptorImageInfo _images[3];
                vk::WriteDescriptorSet _writes[3];
                for (ui4 i = 0; i < 2; ++i)
                {
                    gbuffer[i] = FlintStd::make_unique<Image2D>(
                        gpu, *device, sceneExtent, gbufferFormat,
                        vk::ImageUsageFlagBits::eColorAttachment | vk::ImageUsageFlagBits::eSampled, range);
                    _images[i] = vk::DescriptorImageInfo(*lighting.nearest, *gbuffer[i]->view, sampled);
                    _writes[i] = vk::WriteDescriptorSet(lighting.set, i, 0, 1, textureBinding, &_images[i]);
                }
                _images[2] = vk::DescriptorImageInfo(*lighting.nearest, *depth->view, readOnlyDepth);
                _writes[2] = vk::WriteDescriptorSet(lighting.set, 2, 0, 1, textureBinding, &_images[2]);
                device->updateDescriptorSets(_writes, {});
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

            for (ui4 bits = step.reads | step.writes; bits; bits &= bits - 1)
            {
                const auto _id = static_cast<Image>(bits & (0u - bits));
                auto& _barrier = _barriers[_count++];
                _barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
                _barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
                _barrier.subresourceRange = range;
                switch (_id)
                {
                case Bright:
                    _barrier.image = *bright->image;
                    break;
                case Glow:
                    _barrier.image = *glow->image;
                    break;
                case SceneColor:
                    _barrier.image = *scene->image;
                    break;
                case Multisample:
                    _barrier.image = *multisample->image;
                    break;
                case Shadow:
                    _barrier.image = *lights.shadow->image;
                    _barrier.subresourceRange = depthRange;
                    break;
                case Depth:
                    _barrier.image = *depth->image;
                    _barrier.subresourceRange = depthRange;
                    break;
                case Albedo:
                case Normal:
                    _barrier.image = *gbuffer[_id == Normal]->image;
                    break;
                case BackBuffer:
                    _barrier.image = swapchain.images[swapchain.index];
                    break;
                }

                if (step.reads & _id)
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
                commands.cmd.pipelineBarrier(_src, _dst, {}, {}, {},
                                                 vk::ArrayProxy<const vk::ImageMemoryBarrier>(_count, _barriers));
            }
        }

        void BeginShadow()
        {
            SetViewport(lights.extent);
            vk::RenderingAttachmentInfo _depth;
            _depth.imageView = *lights.shadow->view;
            _depth.imageLayout = depthLayout;
            _depth.loadOp = vk::AttachmentLoadOp::eClear;
            _depth.storeOp = vk::AttachmentStoreOp::eStore;
            _depth.clearValue.depthStencil = vk::ClearDepthStencilValue(1.f, 0);
            commands.cmd.beginRendering({ {}, { { 0, 0 }, lights.extent }, 1, 0, 0, nullptr, &_depth });
        }

        void PrepareGraph(FlintStd::span<const RenderGraph::DynamicGraph::Step> steps)
        {
            // NOTE: The previous frame fence protects both descriptor updates and target replacement.
            graphSlots.resize(steps.size());
            for (::size i = 0; i < steps.size(); ++i)
            {
                auto& _slot = graphSlots[i];
                const auto& _step = steps[i];
                const auto _size = _step.size.Resolve(sceneExtent.width, sceneExtent.height);
                const vk::Extent2D _extent(_size.width, _size.height);
                if (_extent.width > maxSceneExtent.width || _extent.height > maxSceneExtent.height)
                {
                    throw FlintStd::invalid_argument("Render target exceeds device limits");
                }
                const bool _compute = postShaders.at(_step.pass.shader).compute;
                if (!_compute && !_slot.inputs)
                {
                    _slot.inputs = FlintStd::make_unique<FullscreenPass>(*device, 3);
                }

                // NOTE: The final graph writer feeds the existing post chain through its first scratch image.
                if (i + 1 == steps.size() || _step.owner != i)
                {
                    _slot.target.reset();
                }
                else if (!_slot.target || _slot.extent != _extent || _slot.format != _step.format ||
                         _slot.compute != _compute)
                {
                    const auto _usage = vk::ImageUsageFlagBits::eSampled |
                                        (_compute ? vk::ImageUsageFlagBits::eStorage : vk::ImageUsageFlagBits::eColorAttachment);
                    _slot.target = FlintStd::make_unique<Image2D>(gpu, *device, _extent, ColorFormat(_step.format),
                                                               _usage, range);
                    _slot.format = _step.format;
                }
                _slot.extent = _extent;
                _slot.compute = _compute;
                vk::ImageView _sources[3];
                for (ui4 j = 0; j < _step.sources.size(); ++j)
                {
                    const auto _source = _step.sources[j];
                    const auto& _image = _source ? *graphSlots[steps[_source - 1].owner].target : *scene;
                    _sources[j] = *_image.view;
                    if (!_compute)
                    {
                        _slot.inputs->SetSource(*device, _sources[j], ScaleFilter::Linear, j);
                    }
                }
                if (_compute)
                {
                    const auto& _target = graphSlots[_step.owner].target;
                    const auto& _dst = _target ? *_target : *scratch;
                    _slot.bindings.Update(*device, *compute.sets, *horizontal.linear, _sources, *_dst.view);
                }
            }
        }

        void RunPost(FlintStd::span<const PostPass> passes, const CameraConstants& camera, bool useDeferred,
                     FlintStd::span<const RenderGraph::DynamicGraph::Step> steps)
        {
            using Access = vk::AccessFlagBits;
            using Stage = vk::PipelineStageFlagBits;
            const auto _cmd = commands.cmd;
            struct Parameters
            {
                float user[4];
                float projection[4];
                ui4 deferred;
            };
            static_assert(sizeof(Parameters) == 36);
            Parameters _params{};
            _params.deferred = ui4(useDeferred);
            FlintStd::memcpy(_params.projection, camera.projection, sizeof(_params.projection));
            constexpr auto _readers = Stage::eFragmentShader | Stage::eComputeShader;
            const auto _draw = [&](const PostPass& pass, const FullscreenPass& input, const Image2D& dst,
                                   vk::Extent2D extent)
            {
                SetViewport(extent);
                vk::ImageMemoryBarrier _barrier({}, Access::eColorAttachmentWrite, vk::ImageLayout::eUndefined,
                                                attachment, VK_QUEUE_FAMILY_IGNORED, VK_QUEUE_FAMILY_IGNORED,
                                                *dst.image, range);
                _cmd.pipelineBarrier(_readers, output, {}, {}, {}, _barrier);

                vk::RenderingAttachmentInfo _target;
                _target.imageView = *dst.view;
                _target.imageLayout = attachment;
                _target.loadOp = vk::AttachmentLoadOp::eDontCare;
                _target.storeOp = vk::AttachmentStoreOp::eStore;
                _cmd.beginRendering({ {}, { { 0, 0 }, extent }, 1, 0, 1, &_target });
                _cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, *postShaders.at(pass.shader).pipeline);
                // NOTE: Forward and trace shaders branch on deferred before reading set 1.
                const vk::DescriptorSet _sets[]{ input.set, useDeferred ? lighting.set : input.set };
                _cmd.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, *postLayout, 0, _sets, {});
                FlintStd::memcpy(_params.user, pass.parameters, sizeof(_params.user));
                _cmd.pushConstants(*postLayout, fragment, 0, sizeof(_params), &_params);
                _cmd.draw(3, 1, 0, 0);
                _cmd.endRendering();

                _barrier.oldLayout = attachment;
                _barrier.newLayout = sampled;
                _barrier.srcAccessMask = Access::eColorAttachmentWrite;
                _barrier.dstAccessMask = Access::eShaderRead;
                _cmd.pipelineBarrier(output, _readers, {}, {}, {}, _barrier);
            };

            for (::size i = 0; i < steps.size(); ++i)
            {
                const auto& _slot = graphSlots[i];
                const auto& _target = graphSlots[steps[i].owner].target;
                const auto& _dst = _target ? *_target : *scratch;
                const auto& _pass = steps[i].pass;
                if (!_slot.compute)
                {
                    _draw(_pass, *_slot.inputs, _dst, _slot.extent);
                    continue;
                }

                constexpr auto _general = vk::ImageLayout::eGeneral;
                vk::ImageMemoryBarrier _write({}, Access::eShaderWrite, vk::ImageLayout::eUndefined, _general,
                                              VK_QUEUE_FAMILY_IGNORED, VK_QUEUE_FAMILY_IGNORED, *_dst.image, range);
                _cmd.pipelineBarrier(_readers, Stage::eComputeShader, {}, {}, {}, _write);
                compute.Dispatch(_cmd, *postShaders.at(_pass.shader).pipeline, _slot.bindings.set,
                                   _pass.parameters, _slot.extent);
                vk::ImageMemoryBarrier _read(Access::eShaderWrite, Access::eShaderRead, _general, sampled,
                                             VK_QUEUE_FAMILY_IGNORED, VK_QUEUE_FAMILY_IGNORED, *_dst.image, range);
                _cmd.pipelineBarrier(Stage::eComputeShader, _readers, {}, {}, {}, _read);
            }

            ::size _index = steps.empty() ? 0 : 1;
            for (const auto& pass : passes)
            {
                if (pass.Supports(useDeferred))
                {
                    const auto& _dst = _index % 2 ? *scene : *scratch;
                    _draw(pass, *postInputs[_index % 2], _dst, sceneExtent);
                    ++_index;
                }
            }
        }

        void Blur(bool isHorizontal)
        {
            SetViewport(bloomExtent);
            const auto _cmd = commands.cmd;
            vk::RenderingAttachmentInfo _target;
            _target.imageView = isHorizontal ? *bright->view : *glow->view;
            _target.imageLayout = attachment;
            _target.loadOp = vk::AttachmentLoadOp::eDontCare;
            _target.storeOp = vk::AttachmentStoreOp::eStore;
            _cmd.beginRendering({ {}, { { 0, 0 }, bloomExtent }, 1, 0, 1, &_target });

            const float _params[]{ isHorizontal ? 1.f / bloomExtent.width : 0.f,
                                   isHorizontal ? 0.f : 1.f / bloomExtent.height,
                                   isHorizontal ? settings.bloomThreshold : 0.f };
            const auto _set = isHorizontal ? horizontal.set : vertical.set;
            _cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, *horizontal.pipeline);
            _cmd.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, *horizontal.layout, 0, _set, {});
            _cmd.pushConstants(*horizontal.layout, fragment, 0, sizeof(_params), _params);
            _cmd.draw(3, 1, 0, 0);
        }

        void LightScene()
        {
            const auto _cmd = commands.cmd;
            vk::RenderingAttachmentInfo _target;
            _target.imageView = *scene->view;
            _target.imageLayout = attachment;
            _target.loadOp = vk::AttachmentLoadOp::eDontCare;
            _target.storeOp = vk::AttachmentStoreOp::eStore;
            vk::RenderingAttachmentInfo _depth;
            _depth.imageView = *depth->view;
            _depth.imageLayout = readOnlyDepth;
            _depth.loadOp = vk::AttachmentLoadOp::eLoad;
            _depth.storeOp = vk::AttachmentStoreOp::eNone;
            _cmd.beginRendering({ {}, { { 0, 0 }, sceneExtent }, 1, 0, 1, &_target, &_depth });
            _cmd.bindPipeline(vk::PipelineBindPoint::eGraphics, *lighting.pipeline);
            _cmd.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, *lighting.layout, 0, lighting.set, {});
            _cmd.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, *lighting.layout, 1, lights.set, {});
            _cmd.draw(3, 1, 0, 0);
        }

        void BeginScene(Color01 background, bool opaque, bool useDeferred)
        {
            auto _cmd = commands.cmd;
            const auto& _color = multisample ? *multisample : *scene;
            vk::RenderingAttachmentInfo _target;
            _target.imageView = *_color.view;
            _target.imageLayout = attachment;
            _target.loadOp = vk::AttachmentLoadOp::eClear;
            _target.storeOp = vk::AttachmentStoreOp::eStore;
            _target.clearValue.color = vk::ClearColorValue{};
            _target.clearValue.color.float32[0] = background.R();
            _target.clearValue.color.float32[1] = background.G();
            _target.clearValue.color.float32[2] = background.B();
            _target.clearValue.color.float32[3] = background.A();

            if (multisample)
            {
                // NOTE: Only the resolved scene is sampled by the composite pass.
                _target.storeOp = vk::AttachmentStoreOp::eDontCare;
                _target.resolveMode = vk::ResolveModeFlagBits::eAverage;
                _target.resolveImageView = *scene->view;
                _target.resolveImageLayout = attachment;
            }

            if (!opaque)
            {
                _cmd.beginRendering({ {}, { { 0, 0 }, sceneExtent }, 1, 0, 1, &_target });
                return;
            }

            vk::RenderingAttachmentInfo _depth;
            _depth.imageView = *depth->view;
            _depth.imageLayout = depthLayout;
            _depth.loadOp = vk::AttachmentLoadOp::eClear;
            _depth.storeOp = useDeferred ? vk::AttachmentStoreOp::eStore : vk::AttachmentStoreOp::eDontCare;
            _depth.clearValue.depthStencil = vk::ClearDepthStencilValue(1.f, 0);
            vk::RenderingAttachmentInfo _targets[]{ _target, _target };
            if (useDeferred)
            {
                for (ui4 i = 0; i < 2; ++i)
                {
                    _targets[i].imageView = *gbuffer[i]->view;
                }
                // NOTE: Shading code zero preserves the background in the lighting pass.
                _targets[1].clearValue.color = vk::ClearColorValue{};
            }
            _cmd.beginRendering({ {}, { { 0, 0 }, sceneExtent }, 1, 0, useDeferred ? 2u : 1u, _targets, &_depth });
        }

        void UploadPendingResources()
        {
            auto _cmd = commands.cmd;
            for (auto* batch : commands.instances)
            {
                if (batch->staging)
                {
                    vk::BufferCopy _region(0, 0, sizeof(Matrix4x4) * batch->count);
                    _cmd.copyBuffer(*batch->staging->buffer, *batch->models.buffer, _region);
                    commands.transfers.push_back(FlintStd::move(batch->staging));
                }
            }

            for (auto* mesh : commands.resolved)
            {
                if (mesh && mesh->staging)
                {
                    mesh->Upload(_cmd);
                    commands.transfers.push_back(FlintStd::move(mesh->staging));
                }
            }

            if (!commands.transfers.empty())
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

            for (auto* texture : commands.textures)
            {
                if (texture && texture->staging)
                {
                    texture->Upload(_cmd);
                    commands.transfers.push_back(FlintStd::move(texture->staging));
                }
            }
        }

        void BindAndDraw(vk::Pipeline pipeline, vk::PipelineLayout layout, const auto& constants, vk::Buffer vertices,
                         vk::Buffer indices, vk::DeviceSize offset, ui4 count, vk::Buffer indirect = {},
                         bool shadow = false)
        {
            auto _cmd = commands.cmd;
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
        void DrawIndexed(vk::Pipeline pipeline, ::size pass, FlintStd::span<const T> vertices, FlintStd::span<const ui4> indices,
                         vk::PipelineLayout layout, const auto& constants)
        {
            auto& _geometry = commands.geometry[pass];
            _geometry.vertices.Upload(gpu, *device, vertices, vk::BufferUsageFlagBits::eVertexBuffer);
            _geometry.indices.Upload(gpu, *device, indices, vk::BufferUsageFlagBits::eIndexBuffer);

            BindAndDraw(pipeline, layout, constants, *_geometry.vertices.buffer, *_geometry.indices.buffer, 0,
                        static_cast<ui4>(indices.size()));
        }

        void Draw2D(vk::Pipeline pipeline, ::size pass, FlintStd::span<const Vertex2D> vertices,
                    FlintStd::span<const ui4> indices)
        {
            if (indices.empty())
            {
                return;
            }

            Point2D _scale{ 2.f / swapchain.extent.width, 2.f / swapchain.extent.height };
            DrawIndexed(pipeline, pass, vertices, indices, *layout, _scale);
        }

        vk::UniquePipeline CreatePipeline(vk::Format format, vk::PipelineLayout pipelineLayout,
                                          FlintStd::span<const ui4> vertexShader, FlintStd::span<const ui4> fragmentShader,
                                          PipelineKind kind,
                                          vk::SampleCountFlagBits sampleCount = vk::SampleCountFlagBits::e1,
                                          vk::Format depthAttachmentFormat = vk::Format::eUndefined)
        {
            const bool _geometry = kind == PipelineKind::Geometry;
            const bool _shadow = kind == PipelineKind::Shadow;
            const bool _transparent = kind == PipelineKind::Transparent;
            const bool _depthOnly = kind == PipelineKind::ForwardDepth;
            const bool _equal = kind == PipelineKind::ForwardEqual;
            const bool _mesh = _shadow || _geometry || kind == PipelineKind::Opaque || _transparent || _depthOnly || _equal;
            const bool _fullscreen = kind == PipelineKind::Composite;
            const bool _mask = kind == PipelineKind::Mask;

            auto _vs = device->createShaderModuleUnique({ {}, vertexShader.size_bytes(), vertexShader.data() });
            vk::UniqueShaderModule _fs;
            if (!_shadow && !_depthOnly)
            {
                _fs = device->createShaderModuleUnique({ {}, fragmentShader.size_bytes(), fragmentShader.data() });
            }
            vk::PipelineShaderStageCreateInfo _stages[] = {
                { {}, vertex, *_vs, "main" }, { {}, vk::ShaderStageFlagBits::eFragment, _fs.get(), "main" }
            };

            const auto _stride = _mesh ? sizeof(Vertex3D) : _mask ? sizeof(MaskVertex) : sizeof(Vertex2D);
            vk::VertexInputBindingDescription _binding(0, static_cast<ui4>(_stride), vk::VertexInputRate::eVertex);
            vk::VertexInputAttributeDescription _attributes[] = {
                { 0, 0, _mesh ? vk::Format::eR32G32B32Sfloat : vk::Format::eR32G32Sfloat, 0 },
                { 1, 0, vk::Format::eR32G32B32A32Sfloat,
                  static_cast<ui4>(_mesh ? offsetof(Vertex3D, color) : offsetof(Vertex2D, color)) },
                { 2, 0, vk::Format::eR32G32Sfloat,
                  static_cast<ui4>(_mask ? offsetof(MaskVertex, uv) : offsetof(Vertex3D, u)) },
                { 3, 0, vk::Format::eR32G32B32Sfloat, offsetof(Vertex3D, normal) }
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
            vk::PipelineMultisampleStateCreateInfo _samples({}, sampleCount);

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
                                                 &_raster, &_samples, nullptr, &_colors, &_dynamic, pipelineLayout);
            vk::PipelineDepthStencilStateCreateInfo _depth;
            if (depthAttachmentFormat != vk::Format::eUndefined)
            {
                _depth.depthTestEnable = _mesh;
                _depth.depthWriteEnable = _mesh && !_transparent && !_equal;
                // NOTE: At identical depth, the last opaque fragment wins with or without the prepass.
                _depth.depthCompareOp = _equal                  ? vk::CompareOp::eEqual
                                      : _shadow || _transparent ? vk::CompareOp::eLess
                                                                : vk::CompareOp::eLessOrEqual;
                _rendering.depthAttachmentFormat = depthAttachmentFormat;
                _info.pDepthStencilState = &_depth;
            }

            _info.pNext = &_rendering;
#ifdef _DEBUG
            ++display.pipelineCount;
#endif
            return device->createGraphicsPipelineUnique(*cache, _info).value;
        }

        void SetViewport(vk::Extent2D extent)
        {
            commands.cmd.setViewport(0, vk::Viewport(0, 0, float(extent.width), float(extent.height), 0, 1));
            commands.cmd.setScissor(0, vk::Rect2D({}, extent));
        }

        void PrepareScene(bool singleSample, bool debug, ::size postCount, bool storage)
        {
            const auto _output = swapchain.extent;
            const float _scale = FlintStd::min({ settings.renderScale, float(maxSceneExtent.width) / _output.width,
                                            float(maxSceneExtent.height) / _output.height });
            const vk::Extent2D _extent(FlintStd::max(1u, ui4(_output.width * _scale + 0.5f)),
                                       FlintStd::max(1u, ui4(_output.height * _scale + 0.5f)));
            const bool _resize = !scene || _extent != sceneExtent;
            if (_resize)
            {
                scene = FlintStd::make_unique<Image2D>(
                    gpu, *device, _extent, sceneFormat,
                    vk::ImageUsageFlagBits::eColorAttachment | vk::ImageUsageFlagBits::eSampled, range);
                sceneExtent = _extent;
                display.sceneWidth = _extent.width;
                display.sceneHeight = _extent.height;
            }

            if (_resize || settings.path == RenderingPath::Forward)
            {
                gbuffer = {};
            }
            const auto _count = singleSample ? 1u : display.SelectSampleCount(settings.samples);
            if (_resize || _count != display.samples)
            {
                multisample.reset();
                depth.reset();
                gbuffer = {};
                samples = static_cast<vk::SampleCountFlagBits>(_count);
                if (_count > 1)
                {
                    multisample =
                        FlintStd::make_unique<Image2D>(gpu, *device, _extent, sceneFormat,
                                                  vk::ImageUsageFlagBits::eColorAttachment, range, samples);
                }

                display.samples = _count;
            }

            const bool _odd = postCount % 2 != 0;
            const bool _rebind = _resize || _odd != useScratch || storage != storageScratch;
            if (!postCount)
            {
                scratch.reset();
            }
            else if (_resize || !scratch || storage != storageScratch)
            {
                auto _usage = vk::ImageUsageFlagBits::eColorAttachment | vk::ImageUsageFlagBits::eSampled;
                if (storage)
                {
                    _usage |= vk::ImageUsageFlagBits::eStorage;
                }
                scratch = FlintStd::make_unique<Image2D>(gpu, *device, _extent, sceneFormat, _usage, range);
                for (ui4 i = 0; i < 3; ++i)
                {
                    postInputs[0]->SetSource(*device, *scene->view, ScaleFilter::Linear, i);
                    postInputs[1]->SetSource(*device, *scratch->view, ScaleFilter::Linear, i);
                }
            }
            storageScratch = storage;
            useScratch = _odd;
            const auto _source = _odd ? *scratch->view : *scene->view;
            const bool _bloom = !debug && settings.bloomStrength > 0.f;
            if (_resize || _bloom != bool(glow))
            {
                if (_bloom)
                {
                    bloomExtent = vk::Extent2D((_extent.width + 1) / 2, (_extent.height + 1) / 2);
                    constexpr auto _usage = vk::ImageUsageFlagBits::eColorAttachment | vk::ImageUsageFlagBits::eSampled;
                    bright = FlintStd::make_unique<Image2D>(gpu, *device, bloomExtent, sceneFormat, _usage, range);
                    glow = FlintStd::make_unique<Image2D>(gpu, *device, bloomExtent, sceneFormat, _usage, range);
                    horizontal.SetSource(*device, _source, ScaleFilter::Linear);
                    vertical.SetSource(*device, *bright->view, ScaleFilter::Linear);
                }
                else
                {
                    bright.reset();
                    glow.reset();
                }

                // NOTE: Keep the second sampler valid even when bloom is disabled.
                composite.SetSource(*device, _bloom ? *glow->view : *scene->view, ScaleFilter::Linear, 1);
            }
            else if (_bloom && _rebind)
            {
                horizontal.SetSource(*device, _source, ScaleFilter::Linear);
            }

            if (_rebind || boundFilter != settings.filter)
            {
                composite.SetSource(*device, _source, settings.filter);
                boundFilter = settings.filter;
            }
        }

        vk::PresentModeKHR SelectPresentMode()
        {
            const auto _modes = gpu.getSurfacePresentModesKHR(*surface);
            const auto _requested = settings.presentMode;
            const auto _mode = _requested == PresentMode::Immediate ? vk::PresentModeKHR::eImmediate
                               : _requested == PresentMode::Mailbox ? vk::PresentModeKHR::eMailbox
                                                                    : vk::PresentModeKHR::eFifo;
            if (FlintStd::find(_modes.begin(), _modes.end(), _mode) != _modes.end())
            {
                display.presentMode = _requested;
                return _mode;
            }

            display.presentMode = PresentMode::Fifo;
            return vk::PresentModeKHR::eFifo;
        }

        bool Resize()
        {
            auto _caps = gpu.getSurfaceCapabilitiesKHR(*surface);
            swapchain.extent = _caps.currentExtent;
            if (!swapchain.extent.width || !swapchain.extent.height)
            {
                return false;
            }

            device->waitIdle();

            auto _formats = gpu.getSurfaceFormatsKHR(*surface);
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
                _count = FlintStd::max(3u, _count);
            }

            if (_caps.maxImageCount)
            {
                _count = FlintStd::min(_count, _caps.maxImageCount);
            }
            vk::SwapchainCreateInfoKHR _info(
                {}, *surface, _count, _format.format, _format.colorSpace, swapchain.extent, 1,
                vk::ImageUsageFlagBits::eColorAttachment, vk::SharingMode::eExclusive, 0, nullptr,
                _caps.currentTransform, vk::CompositeAlphaFlagBitsKHR::eOpaque, _mode, true, swapchain.chain.get());

            swapchain.views.clear();
            swapchain.ready.clear();
            swapchain.chain = device->createSwapchainKHRUnique(_info);
            const auto _images = device->getSwapchainImagesKHR(*swapchain.chain);
            swapchain.images = { _images.begin(), _images.end() };
            for (auto image : swapchain.images)
            {
                swapchain.views.push_back(
                    device->createImageViewUnique({ {}, image, vk::ImageViewType::e2D, _format.format, {}, range }));
                swapchain.ready.push_back(device->createSemaphoreUnique({}));
            }

            if (_format.format != outputFormat)
            {
                maskPipeline.reset();
                overlay = CreatePipeline(_format.format, *layout, vertexCode, fragmentCode, PipelineKind::Flat);
                composite.pipeline = CreatePipeline(_format.format, *composite.layout, compositeVertex,
                                                        compositeFragment, PipelineKind::Composite);
                store.Save(*device, *cache);
                outputFormat = _format.format;
            }

            display.outputWidth = swapchain.extent.width;
            display.outputHeight = swapchain.extent.height;
            display.imageCount = static_cast<ui4>(swapchain.images.size());
            swapchain.dirty = false;

            return true;
        }
    };

    RenderContext::RenderContext(HWND window)
        : m_state(FlintStd::make_unique<State>(window))
    {
    }
    RenderContext::~RenderContext() = default;

    bool RenderContext::SetSettings(const GraphicsSettings& settings) noexcept
    {
        if (!settings.IsValid())
        {
            return false;
        }

        if (m_state->settings.presentMode != settings.presentMode)
        {
            m_state->swapchain.dirty = true;
        }

        m_state->settings = settings;
        return true;
    }

    GraphicsSettings RenderContext::GetSettings() const noexcept
    {
        return m_state->settings;
    }

    DisplayInfo RenderContext::GetDisplayInfo() const noexcept
    {
        return m_state->display;
    }

    TextureHandle RenderContext::CreateTexture(ui4 width, ui4 height, FlintStd::span<const Color32> pixels)
    {
        const auto _limit = m_state->gpu.getProperties().limits.maxImageDimension2D;
        if (!width || !height || width > _limit || height > _limit || ui8(width) * height != pixels.size())
        {
            throw FlintStd::invalid_argument("Invalid RGBA8 texture dimensions or pixel count");
        }

        static FlintStd::atomic<ui8> _next{ 1 };
        const auto _handle = static_cast<TextureHandle>(_next.fetch_add(1, FlintStd::memory_order_relaxed));
        auto _texture =
            FlintStd::make_unique<Texture>(m_state->gpu, *m_state->device, m_state->bindings, width, height, pixels);
        m_state->textures.emplace(_handle, FlintStd::move(_texture));
        return _handle;
    }

    void RenderContext::DestroyTexture(TextureHandle texture)
    {
        auto _it = m_state->textures.find(texture);
        if (_it == m_state->textures.end())
        {
            throw FlintStd::invalid_argument("Unknown texture handle");
        }

        m_state->commands.retiredTextures.push_back(FlintStd::move(_it->second));
        m_state->textures.erase(_it);
    }

    InstanceHandle RenderContext::CreateInstances(FlintStd::span<const Matrix4x4> models)
    {
        const auto _limits = m_state->gpu.getProperties().limits;
        if (models.empty() || models.size_bytes() > _limits.maxStorageBufferRange ||
            models.size() > 64ull * _limits.maxComputeWorkGroupCount[0])
        {
            throw FlintStd::invalid_argument("Invalid instance batch size");
        }

        for (const auto& model : models)
        {
            const auto& _m = model.values;
            if (!model.IsAffine() || !FlintStd::ranges::all_of(_m, [](float value) { return FlintStd::isfinite(value); }))
            {
                throw FlintStd::invalid_argument("Instance transforms must be finite affine matrices");
            }
        }

        static FlintStd::atomic<ui8> _next{ 1 };
        const auto _handle = static_cast<InstanceHandle>(_next.fetch_add(1, FlintStd::memory_order_relaxed));
        auto _data = FlintStd::make_unique<Vulkan::InstanceData>(m_state->gpu, *m_state->device, models);
        m_state->instances.emplace(_handle, FlintStd::move(_data));
        return _handle;
    }

    void RenderContext::DestroyInstances(InstanceHandle instances)
    {
        auto _it = m_state->instances.find(instances);
        if (_it == m_state->instances.end())
        {
            throw FlintStd::invalid_argument("Unknown instance handle");
        }

        m_state->commands.retiredInstances.push_back(FlintStd::move(_it->second));
        m_state->instances.erase(_it);
    }

    PostShader RenderContext::CreatePostShader(FlintStd::span<const ui4> spirv, TargetFormat format,
                                                PostStage stage)
    {
        if (spirv.size() < 5 || spirv.front() != 0x07230203u)
        {
            throw FlintStd::invalid_argument("Expected a SPIR-V module");
        }
        auto& _s = *m_state;
        using Feature = vk::FormatFeatureFlagBits;
        const bool _compute = stage == PostStage::Compute;
        if ((_compute && format != TargetFormat::RGBA16Float) || (!_compute && stage != PostStage::Fragment))
        {
            throw FlintStd::invalid_argument("Compute passes require an RGBA16Float storage image");
        }
        auto _required = Feature::eColorAttachment | Feature::eSampledImage | Feature::eSampledImageFilterLinear;
        if (_compute)
        {
            _required |= Feature::eStorageImage;
        }
        const auto _format = ColorFormat(format);
        if ((_s.gpu.getFormatProperties(_format).optimalTilingFeatures & _required) != _required)
        {
            throw FlintStd::invalid_argument("Unsupported render target format");
        }

        for (auto& input : _s.postInputs)
        {
            if (!input)
            {
                input = FlintStd::make_unique<FullscreenPass>(*_s.device, 3);
            }
        }

        static FlintStd::atomic<ui8> _next{ 1 };
        if (!_s.postLayout)
        {
            const vk::DescriptorSetLayout _layouts[]{ *_s.postInputs[0]->setLayout, *_s.lighting.setLayout };
            const vk::PushConstantRange _range(fragment, 0, 36);
            _s.postLayout = _s.device->createPipelineLayoutUnique({ {}, 2, _layouts, 1, &_range });
        }
        const auto _id = static_cast<PostShader>(_next.fetch_add(1, FlintStd::memory_order_relaxed));
        auto _pipeline = _compute ? _s.compute.Create(*_s.device, *_s.cache, spirv)
                                  : _s.CreatePipeline(_format, *_s.postLayout, compositeVertex, spirv,
                                                      PipelineKind::Composite);
        _s.postShaders.emplace(_id, State::PostPipeline{ format, _compute, FlintStd::move(_pipeline) });
        return _id;
    }

    void RenderContext::DestroyPostShader(PostShader shader)
    {
        auto& _s = *m_state;
        if (_s.device->waitForFences(*_s.finished, true, UINT64_MAX) != vk::Result::eSuccess)
        {
            throw FlintStd::runtime_error("Frame fence timeout");
        }
        _s.postShaders.erase(shader);
    }

    MeshHandle RenderContext::CreateMesh(FlintStd::span<const Vertex3D> vertices, FlintStd::span<const ui4> indices)
    {
        if (indices.empty() || indices.size() % 3 != 0 || indices.size() > UINT32_MAX)
        {
            throw FlintStd::invalid_argument("Expected a nonempty triangle list");
        }

        for (auto index : indices)
        {
            if (index >= vertices.size())
            {
                throw FlintStd::out_of_range("Mesh index exceeds vertex count");
            }
        }

        // NOTE: Never alias a handle issued by another context or a previously destroyed mesh.
        static FlintStd::atomic<ui8> _next{ 1 };
        const auto _handle = static_cast<MeshHandle>(_next.fetch_add(1, FlintStd::memory_order_relaxed));
        auto _mesh = FlintStd::make_unique<StaticMesh>(m_state->gpu, *m_state->device, vertices, indices);
        m_state->meshes.emplace(_handle, FlintStd::move(_mesh));
        return _handle;
    }

    void RenderContext::DestroyMesh(MeshHandle mesh)
    {
        auto _it = m_state->meshes.find(mesh);
        if (_it == m_state->meshes.end())
        {
            throw FlintStd::invalid_argument("Unknown mesh handle");
        }

        // NOTE: A submitted frame can still reference this allocation.
        m_state->commands.retired.push_back(FlintStd::move(_it->second));
        m_state->meshes.erase(_it);
    }

    bool RenderContext::Render(Color01 background, const Renderer2D& batch)
    {
        return Render(background, FlintStd::span<const Renderer2D>(&batch, 1));
    }

    bool RenderContext::Render(Color01 background, FlintStd::span<const Renderer2D> passes)
    {
        return Render(background, passes, CompositeEffect::Copy, {});
    }

    bool RenderContext::Render(Color01 background, FlintStd::span<const Renderer2D> scene, CompositeEffect effect,
                               FlintStd::span<const Renderer2D> overlays, const Renderer3D* opaque, const TraceScene* trace,
                               FlintStd::span<const PostPass> post, RenderGraph::DynamicGraph* graph, const MaskBatch* masks)
    {
#ifdef FLINT_FLAT_ONLY
        if (opaque || trace || masks || !post.empty() || graph)
        {
            throw FlintStd::invalid_argument("The flat renderer only accepts 2D batches");
        }
#endif
        auto& _s = *m_state;
        auto& _swap = _s.swapchain;
        RECT _rect{};
        GetClientRect(_s.window, &_rect);

        if (IsIconic(_s.window) || !_rect.right || !_rect.bottom)
        {
            _swap.dirty = true;
            return false;
        }

        if (_swap.dirty || _swap.extent.width != ui4(_rect.right) || _swap.extent.height != ui4(_rect.bottom))
        {
            if (!_s.Resize())
            {
                return false;
            }
        }

        if (_s.device->waitForFences(*_s.finished, true, UINT64_MAX) != vk::Result::eSuccess)
        {
            throw FlintStd::runtime_error("Frame fence timeout");
        }

        // NOTE: The previous frame no longer references the scene images or sampler descriptor.
        auto& _lists = _s.commands.lists;
        if (opaque)
        {
            opaque->BuildLists(_lists, _s.settings.shadowResolution != 0);
        }
        else
        {
            _lists.Clear();
        }
        const auto _meshCount = _lists.sources.size();
        const ui4 _shadowSize = _lists.shadow.empty() ? 0 : _s.settings.shadowResolution;
        const bool _deferred = _meshCount && _s.settings.path == RenderingPath::Deferred;
#ifdef _DEBUG
        const ui4 _viewMode = ui4(_s.settings.debugView);
#else
        constexpr ui4 _viewMode = 0;
#endif
        const bool _debug = _meshCount && _viewMode != 0;
        if (trace && (_meshCount || !trace->IsValid()))
        {
            throw FlintStd::invalid_argument("Expected a valid trace scene without raster meshes");
        }

        if (_debug)
        {
            post = {};
        }
        FlintStd::span<const RenderGraph::DynamicGraph::Step> _steps;
        if (graph && !_debug)
        {
            _steps = graph->Compile(_deferred);
            for (const auto& step : _steps)
            {
                const auto _shader = _s.postShaders.find(step.pass.shader);
                if (_shader == _s.postShaders.end() || _shader->second.format != step.format ||
                    (step.kind == RenderGraph::PassKind::Compute && !_shader->second.compute) ||
                    (step.kind == RenderGraph::PassKind::Raster && _shader->second.compute) ||
                    (_shader->second.compute && step.pass.input == PostInput::RequireGBuffer))
                {
                    throw FlintStd::invalid_argument("Incompatible graph shader, target format or G-buffer input");
                }
            }
        }
        ::size _postCount = _steps.empty() ? 0 : 1;
        for (const auto& pass : post)
        {
            _postCount += pass.Supports(_deferred);
            const auto _shader = _s.postShaders.find(pass.shader);
            if (_shader == _s.postShaders.end() || _shader->second.compute ||
                _shader->second.format != TargetFormat::RGBA16Float)
            {
                throw FlintStd::invalid_argument("Expected an HDR post shader");
            }
        }
        const bool _storage = !_steps.empty() && _s.postShaders.at(_steps.back().pass.shader).compute;
        _s.PrepareScene(_deferred || trace, _debug, _postCount, _storage);
        _s.PrepareGraph(_steps);
#ifndef FLINT_FLAT_ONLY
        if (trace)
        {
            _s.PrepareTrace(*trace);
        }
#endif
        _s.tracer.Prepare(_s.gpu, *_s.device, _s.sceneExtent, trace);
        _s.display.traceSamples = _s.tracer.samples;
        auto& _frame = _s.commands;
        _frame.transfers.clear();
        _frame.retired.clear();
        auto& _instancing = _s.instancing;
#ifdef _DEBUG
        _s.timer.Read(*_s.device, _s.display.timings);
        _instancing.ReadStats(_s.display);
#endif
        _frame.retiredInstances.clear();
        _frame.instances.clear();
        _frame.resolved.clear();
        _frame.retiredTextures.clear();
        _frame.textures.clear();

        auto _dynamicCount = scene.size() + overlays.size();
        CameraConstants _camera{};
        if (_meshCount)
        {
            for (auto source : _lists.sources)
            {
                const auto& _draw = opaque->m_draws[source];
                if (!_draw.material.IsValid())
                {
                    throw FlintStd::invalid_argument("Invalid surface material");
                }

                Texture* _texture = nullptr;
                if (_draw.material.texture != TextureHandle::None)
                {
                    const auto _found = _s.textures.find(_draw.material.texture);
                    if (_found == _s.textures.end())
                    {
                        throw FlintStd::invalid_argument("Unknown texture handle");
                    }

                    _texture = _found->second.get();
                }

                _frame.textures.push_back(_texture);
                if (_draw.mesh == MeshHandle::Invalid && !_draw.indices.empty())
                {
                    _frame.resolved.push_back(nullptr);
                    ++_dynamicCount;
                    continue;
                }

                const auto _it = _s.meshes.find(_draw.mesh);
                if (_it == _s.meshes.end())
                {
                    throw FlintStd::invalid_argument("Unknown mesh handle");
                }

                _frame.resolved.push_back(_it->second.get());
                if (_draw.instances != InstanceHandle::Invalid)
                {
                    const auto _found = _s.instances.find(_draw.instances);
                    if (_found == _s.instances.end())
                    {
                        throw FlintStd::invalid_argument("Unknown instance handle");
                    }

                    const auto _slot = _frame.instances.size();
                    if (_slot == _instancing.batches.size())
                    {
                        _instancing.batches.emplace_back(*_s.device, *_instancing.layout);
                    }
                    _instancing.batches[_slot].Prepare(_s.gpu, *_s.device, *_found->second,
                                                         _it->second->indexCount);
                    _frame.instances.push_back(_found->second.get());
                }
            }

            const auto& _lens = opaque->camera;
            if (!(_lens.nearPlane > 0 && _lens.farPlane > _lens.nearPlane && FlintStd::isfinite(_lens.farPlane) &&
                  _lens.verticalFov > 0 && _lens.verticalFov < 3.14159265f))
            {
                throw FlintStd::invalid_argument("Invalid perspective parameters");
            }

            const float _y = 1.f / FlintStd::tan(_lens.verticalFov * 0.5f);
            const float _z = _lens.farPlane / (_lens.farPlane - _lens.nearPlane);
            _camera.projection[0] = _y * _swap.extent.height / _swap.extent.width;
            _camera.projection[1] = _y;
            _camera.projection[2] = _z;
            _camera.projection[3] = -_lens.nearPlane * _z;
        }

        if (_meshCount)
        {
            if (!opaque->lighting.IsValid() || !FlintStd::isfinite(opaque->studioIntensity) ||
                opaque->studioIntensity < 0.f)
            {
                throw FlintStd::invalid_argument("Invalid light configuration");
            }
            _s.PrepareGeometry(_deferred);
            LightData _lights{ opaque->lighting, _shadowSize, _viewMode,
                               opaque->camera.farPlane };
            _lights.studio[0] = opaque->studioIntensity;
            FlintStd::memcpy(_lights.projection, _camera.projection, sizeof(_lights.projection));
            _s.lights.Update(_s.gpu, *_s.device, _s.depthFormat, *_s.lighting.nearest, _lights);
        }
        const auto& _pipelines = _s.variants[FlintStd::countr_zero(_s.display.samples)];
        Texture* _atlas = nullptr;
#ifndef FLINT_FLAT_ONLY
        if (masks && !masks->indices.empty())
        {
            _atlas = _s.textures.at(masks->atlas).get();
            _frame.textures.push_back(_atlas);
            if (!_s.maskPipeline)
            {
                static constexpr ui4 _maskVertex[] =
#include "mask2d.vert.inc"
                    ;
                static constexpr ui4 _maskFragment[] =
#include "mask2d.frag.inc"
                    ;
                _s.maskPipeline = _s.CreatePipeline(_s.outputFormat, *_s.maskLayout, _maskVertex,
                                                       _maskFragment, PipelineKind::Mask);
            }
        }
#endif
        _frame.geometry.resize(_dynamicCount + (_atlas ? 1 : 0));
        _frame.transfers.reserve(_meshCount * 2 + _frame.instances.size());

        // NOTE: Upload each dynamic mesh once before either pass consumes it.
        auto _slot = scene.size() + overlays.size();
        for (::size i = 0; i < _meshCount; ++i)
        {
            if (!_frame.resolved[i])
            {
                const auto& _draw = opaque->m_draws[_lists.sources[i]];
                auto& _geometry = _frame.geometry[_slot++];
                _geometry.vertices.Upload(_s.gpu, *_s.device, _draw.vertices,
                                            vk::BufferUsageFlagBits::eVertexBuffer);
                _geometry.indices.Upload(_s.gpu, *_s.device, _draw.indices,
                                           vk::BufferUsageFlagBits::eIndexBuffer);
            }
        }

        try
        {
            auto _result = _s.device->acquireNextImageKHR(*_swap.chain, UINT64_MAX, *_s.acquired);
            _swap.index = _result.value;
            _swap.dirty = _result.result == vk::Result::eSuboptimalKHR;
        }
        catch (const vk::OutOfDateKHRError&)
        {
            _swap.dirty = true;
            return false;
        }

        auto _cmd = _s.commands.cmd;
        _s.device->resetCommandPool(*_s.commands.pool);
        _cmd.begin({ vk::CommandBufferUsageFlagBits::eOneTimeSubmit });
#ifdef _DEBUG
        _s.timer.Begin(_cmd, _s.settings.gpuTiming);
#endif
        _s.UploadPendingResources();
#ifdef _DEBUG
        _s.timer.Mark(_cmd, &GpuTimings::uploadMs);
#endif

        if (!_frame.instances.empty())
        {
            ui4 _batch = 0;
            for (::size i = 0; i < _meshCount; ++i)
            {
                const auto& _draw = opaque->m_draws[_lists.sources[i]];
                if (_draw.instances != InstanceHandle::Invalid)
                {
                    const Vulkan::CullConstants _constants{
                        _draw.modelView,      _frame.resolved[i]->bounds,      opaque->camera.nearPlane,
                        opaque->camera.farPlane, _frame.instances[_batch]->count, ui4(_s.settings.frustumCulling)
                    };
                    _instancing.Dispatch(_cmd, _s.lights.set, _batch++, _constants);
                }
            }
            Vulkan::InstancePipeline::Finish(_cmd);
#ifdef _DEBUG
            _s.timer.Mark(_cmd, &GpuTimings::cullMs);
#endif
        }

        const bool _prepass = !_deferred && !_lists.opaque.empty() && _s.settings.forward.depthPrepass;
        const auto& _surfaces = _deferred ? _s.deferred : _prepass ? _pipelines.equal : _pipelines.forward;
        if (_meshCount && _s.lights.pendingFallback)
        {
            // NOTE: Transition the unused 1x1 binding once, without recording a shadow pass.
            vk::ImageMemoryBarrier _ready({}, vk::AccessFlagBits::eShaderRead, vk::ImageLayout::eUndefined, sampled,
                                          VK_QUEUE_FAMILY_IGNORED, VK_QUEUE_FAMILY_IGNORED,
                                          *_s.lights.shadow->image, depthRange);
            _cmd.pipelineBarrier(vk::PipelineStageFlagBits::eTopOfPipe, vk::PipelineStageFlagBits::eFragmentShader, {},
                                 {}, {}, _ready);
        }

        vk::DescriptorSet _bound;
        const auto _drawMesh = [&](::size index, ::size slot, const Vulkan::InstanceBatch* batch, bool shadow,
                                   const State::SurfacePipelines& surfaces, bool depthOnly = false)
        {
            const auto& _draw = opaque->m_draws[_lists.sources[index]];
            const auto _set = batch ? batch->set : _instancing.direct->set;
            if (_set != _bound)
            {
                _cmd.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, *_s.meshLayout, 2, _set, {});
                _bound = _set;
            }

            _camera.instanceStart = batch ? 1u + (shadow ? batch->count : 0u) : 0u;
            _camera.modelView = _draw.modelView;
            _camera.tint = _draw.material.tint;
            _camera.surface[0] = static_cast<float>(_draw.material.shading);
            _camera.surface[1] = _draw.material.metallic;
            _camera.surface[2] = _draw.material.roughness;

            const auto* _texture = _frame.textures[index];
            if (_texture && !shadow && !depthOnly)
            {
                const auto _set = _draw.material.filter == TextureFilter::Nearest ? _texture->nearest
                                  : _s.settings.anisotropy                        ? _texture->anisotropic
                                                                                      : _texture->linear;
                _cmd.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, *_s.meshLayout, 0, _set, {});
            }

            const auto _pipeline = shadow    ? *_s.lights.pipeline
                                 : depthOnly ? *_pipelines.depthOnly
                                             : surfaces.Select(_draw.material);
            if (const auto* _mesh = _frame.resolved[index])
            {
                const auto _buffer = *_mesh->storage.buffer;
                _s.BindAndDraw(_pipeline, *_s.meshLayout, _camera, _buffer, _buffer, _mesh->indexOffset,
                               _mesh->indexCount, batch ? *batch->commands.buffer : vk::Buffer{}, shadow);
            }
            else
            {
                const auto& _geometry = _frame.geometry[slot];
                _s.BindAndDraw(_pipeline, *_s.meshLayout, _camera, *_geometry.vertices.buffer,
                               *_geometry.indices.buffer, 0, ui4(_draw.indices.size()));
            }
        };

        const auto& _basePlan = trace ? RenderGraph::tracePlans[_s.glow != nullptr]
                                  : RenderGraph::Select(_meshCount != 0, _deferred, _s.multisample != nullptr,
                                                        _shadowSize != 0, _s.glow != nullptr);
        const auto _plan = _postCount ? RenderGraph::WithPost(_basePlan) : _basePlan;
        for (ui4 index = 0; index < _plan.count; ++index)
        {
            const auto& _step = _plan.steps[index];
            _s.Transition(_step);
            _bound = nullptr;
            switch (_step.pass)
            {
            case RenderGraph::Pass::PostProcess:
                _s.RunPost(post, _camera, _deferred, _steps);
#ifdef _DEBUG
                _s.timer.EndPass(_cmd, _step.pass);
#endif
                continue;
            case RenderGraph::Pass::PathTrace:
                if (_s.tracer.samples < trace->sampleLimit)
                {
                    _s.tracer.Trace(_cmd);
                }
                _s.SetViewport(_s.sceneExtent);
                _s.BeginScene(background, false, false);
                _s.tracer.Resolve(_cmd);
                break;
            case RenderGraph::Pass::ShadowMap:
            case RenderGraph::Pass::Scene:
            case RenderGraph::Pass::Geometry:
            {
                const bool _shadow = _step.pass == RenderGraph::Pass::ShadowMap;
                if (_shadow)
                {
                    _s.BeginShadow();
                }
                else
                {
                    _s.SetViewport(_s.sceneExtent);
                    _s.BeginScene(background, _meshCount != 0, _deferred);
                }

                if (_meshCount)
                {
                    _cmd.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, *_s.meshLayout, 1, _s.lights.set,
                                            {});
                }
                const auto& _list = _shadow ? _lists.shadow : _lists.opaque;
                const auto _submit = [&](bool depthOnly)
                {
                    for (const auto& item : _list)
                    {
                        const auto* _batch = item.batch == SIZE_MAX ? nullptr : &_instancing.batches[item.batch];
                        const ::size _geometry = scene.size() + overlays.size() + item.dynamic;
                        _drawMesh(item.index, _geometry, _batch, _shadow, _surfaces, depthOnly);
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
                _s.SetViewport(_s.sceneExtent);
                _s.LightScene();
                break;
            case RenderGraph::Pass::BloomHorizontal:
            case RenderGraph::Pass::BloomVertical:
                _s.Blur(_step.pass == RenderGraph::Pass::BloomHorizontal);
                break;
            case RenderGraph::Pass::Composite:
            {
                _s.SetViewport(_swap.extent);
                vk::RenderingAttachmentInfo _target;
                _target.imageLayout = attachment;
                _target.storeOp = vk::AttachmentStoreOp::eStore;
                _target.imageView = *_swap.views[_swap.index];
                _target.loadOp = vk::AttachmentLoadOp::eDontCare;
                _cmd.beginRendering({ {}, { { 0, 0 }, _swap.extent }, 1, 0, 1, &_target });
                if (_debug)
                {
                    // NOTE: Inspect raw channels without exposure, tone mapping or color grading.
                    _s.composite.Draw(_cmd, CompositeEffect::Copy, GraphicsSettings{});
                }
                else
                {
                    const bool _encode = trace && _s.outputFormat != vk::Format::eB8G8R8A8Srgb &&
                                         _s.outputFormat != vk::Format::eR8G8B8A8Srgb;
                    _s.composite.Draw(_cmd, effect, _s.settings, _encode);
                }

                for (::size i = 0; i < overlays.size(); ++i)
                {
                    _s.Draw2D(*_s.overlay, scene.size() + i, overlays[i].m_vertices, overlays[i].m_indices);
                }
                if (_atlas)
                {
                    const Point2D _scale{ 2.f / _swap.extent.width, 2.f / _swap.extent.height };
                    _cmd.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, *_s.maskLayout, 0,
                                            _atlas->nearest, {});
                    _s.DrawIndexed(*_s.maskPipeline, _dynamicCount, masks->vertices, masks->indices,
                                   *_s.maskLayout, _scale);
                }

                break;
            }
            case RenderGraph::Pass::Present:
#ifdef _DEBUG
                _s.timer.EndPass(_cmd, _step.pass);
#endif
                continue;
            }

            // NOTE: Keep scene sprites in the pass that produces the final scene color.
            if (_step.writes & RenderGraph::SceneColor)
            {
                if (!_lists.transparent.empty())
                {
                    _cmd.bindDescriptorSets(vk::PipelineBindPoint::eGraphics, *_s.meshLayout, 1, _s.lights.set,
                                            {});
                    for (const auto& item : _lists.transparent)
                    {
                        _drawMesh(item.index, scene.size() + overlays.size() + item.dynamic, nullptr, false,
                                  _pipelines.transparent);
                    }
                }

                const auto& _flat = _meshCount ? _pipelines.flatWithDepth : _pipelines.flat;
                for (::size i = 0; i < scene.size(); ++i)
                {
                    _s.Draw2D(*_flat, i, scene[i].m_vertices, scene[i].m_indices);
                }
            }
            _cmd.endRendering();
#ifdef _DEBUG
            _s.timer.EndPass(_cmd, _step.pass);
#endif
        }

        _cmd.end();

        // NOTE: Reuse a presentation semaphore only after reacquiring its image.
        vk::PipelineStageFlags _wait = output;
        auto _signal = *_swap.ready[_swap.index];
        _s.device->resetFences(*_s.finished);
        _s.queue.submit(vk::SubmitInfo(1, &*_s.acquired, &_wait, 1, &_cmd, 1, &_signal), *_s.finished);
        if (trace && _s.tracer.samples < trace->sampleLimit)
        {
            _s.display.traceSamples = ++_s.tracer.samples;
        }
#ifdef _DEBUG
        _instancing.submitted = ui4(_frame.instances.size());
#endif
        if (_meshCount)
        {
            _s.lights.pendingFallback = false;
        }

        try
        {
            auto _result = _s.queue.presentKHR({ 1, &_signal, 1, &*_swap.chain, &_swap.index });
            if (_result == vk::Result::eSuboptimalKHR)
            {
                _swap.dirty = true;
            }
        }
        catch (const vk::OutOfDateKHRError&)
        {
            _swap.dirty = true;
            return false;
        }

        return true;
    }
}
