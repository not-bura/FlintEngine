#pragma once

#include "RenderContext.h"
#include <array>
#include <atomic>
#include <stdexcept>
#include <string_view>
#include <utility>
#include <vector>
#ifdef _DEBUG
#include <string>
#include <sstream>
#endif

namespace FlintEngine::RenderGraph
{
    enum class Target : ui8
    {
        Scene,
        Result
    };

    struct TargetSize
    {
        ui4 width = 0;
        ui4 height = 0;
        ui4 divisor = 1;

        constexpr bool operator==(const TargetSize&) const = default;

        constexpr bool IsValid() const noexcept
        {
            return width && height ? divisor == 1 : !width && !height && divisor;
        }

        constexpr TargetSize Resolve(ui4 inputWidth, ui4 inputHeight) const noexcept
        {
            if (width)
            {
                return *this;
            }
            return { 1 + (inputWidth - 1) / divisor, 1 + (inputHeight - 1) / divisor };
        }
    };

    using TextureHandle = Target;

    struct TextureDesc
    {
        TargetSize size;
        TargetFormat format = TargetFormat::RGBA16Float;
    };

    enum class PassKind
    {
        Automatic,
        Raster,
        Compute
    };

    template <PassKind Kind>
    class PassBuilder
    {
    private:
        friend class DynamicGraph;
        std::array<Target, 3> m_inputs{};
        Target m_output = Target::Scene;
        PostPass m_pass{};
        ui4 m_bindings = 0;

        void Output(Target texture)
        {
            if (texture == Target::Scene || m_output != Target::Scene)
            {
                throw std::invalid_argument("Expected one writable graph texture");
            }
            m_output = texture;
        }

    public:
        void UseTexture(TextureHandle texture, ui4 binding = 0)
        {
            if (binding >= m_inputs.size() || (m_bindings & (1u << binding)))
            {
                throw std::invalid_argument("Invalid or duplicate graph texture binding");
            }
            m_bindings |= 1u << binding;
            m_inputs[binding] = texture;
        }

        void SetRenderAttachment(TextureHandle texture) requires (Kind == PassKind::Raster)
        {
            Output(texture);
        }

        void WriteTexture(TextureHandle texture) requires (Kind == PassKind::Compute)
        {
            Output(texture);
        }

        void UseGBuffer() requires (Kind == PassKind::Raster)
        {
            m_pass.input = PostInput::RequireGBuffer;
        }

        void SetParameters(float x, float y = 0.f, float z = 0.f, float w = 0.f)
        {
            m_pass = { m_pass.shader, { x, y, z, w }, m_pass.input };
        }
    };

    class DynamicGraph
    {
    public:
        struct Step
        {
            PostPass pass{};
            TargetSize size;
            TargetFormat format;
            // NOTE: Zero selects the original scene. Other indices refer to earlier steps plus one.
            std::array<size_t, 3> sources{};
            PassKind kind = PassKind::Automatic;
            size_t lastUse = 0;
            size_t owner = 0;
#ifdef _DEBUG
            std::string name;
            ui4 bindings = 0;
#endif
        };

        TextureHandle CreateTexture(TextureDesc desc = {})
        {
            return CreateTarget(desc.size, desc.format);
        }

        template <class Setup>
        void AddRasterPass(std::string_view name, PostShader shader, Setup&& setup)
        {
            Declare<PassKind::Raster>(name, shader, std::forward<Setup>(setup));
        }

        template <class Setup>
        void AddComputePass(std::string_view name, PostShader shader, Setup&& setup)
        {
            Declare<PassKind::Compute>(name, shader, std::forward<Setup>(setup));
        }

        // NOTE: Keep the current graph intact until the replacement compiles.
        template <class RecordPasses>
        void Record(RecordPasses&& record)
        {
            DynamicGraph _next;
            std::forward<RecordPasses>(record)(_next);
            _next.Build();
            _next.m_enabled = m_enabled;
            *this = std::move(_next);
        }

        Target CreateTarget(TargetSize size = {}, TargetFormat format = TargetFormat::RGBA16Float)
        {
            if (!size.IsValid())
            {
                throw std::invalid_argument("Use fixed dimensions or a scene divisor");
            }
            static std::atomic<ui8> _next{ 2 };
            const auto _id = Target(_next.fetch_add(1, std::memory_order_relaxed));
            m_nodes.push_back({ _id, size, format });
            m_dirty = true;
            return _id;
        }

        void AddPass(Target output, PostPass pass, std::array<Target, 3> inputs = {})
        {
            auto& _node = m_nodes[Find(output)];
            if (_node.pass.shader != PostShader::Invalid || pass.shader == PostShader::Invalid)
            {
                throw std::invalid_argument("Expected one valid writer per target");
            }
            for (auto input : inputs)
            {
                if (input == Target::Result || input == output)
                {
                    throw std::invalid_argument("Cannot sample the output of this pass");
                }
                if (input != Target::Scene)
                {
                    Find(input);
                }
            }
            _node.kind = PassKind::Automatic;
#ifdef _DEBUG
            _node.name.clear();
            _node.bindings = 7;
#endif
            _node.inputs = inputs;
            _node.pass = pass;
            m_dirty = true;
        }

        void SetParameters(Target output, float x, float y = 0.f, float z = 0.f, float w = 0.f)
        {
            auto& _node = m_nodes[Find(output)];
            if (_node.pass.shader == PostShader::Invalid)
            {
                throw std::invalid_argument("Missing render target writer");
            }
            _node.pass = { _node.pass.shader, { x, y, z, w }, _node.pass.input };
            if (!m_dirty && _node.slot)
            {
                m_steps[_node.slot - 1].pass = _node.pass;
            }
        }

        void RemovePass(Target output)
        {
            m_nodes[Find(output)].pass = {};
            m_dirty = true;
        }

        void Clear()
        {
            m_nodes.resize(1);
            RemovePass(Target::Result);
        }

        void SetEnabled(bool enabled) noexcept
        {
            m_enabled = enabled;
        }

        std::span<const Step> Compile(bool deferred)
        {
            if (!m_enabled || m_nodes.front().pass.shader == PostShader::Invalid)
            {
                return {};
            }
            if (m_dirty)
            {
                Build();
            }
            if (m_needsGeometry && !deferred)
            {
                return {};
            }
            return m_steps;
        }

#ifdef _DEBUG
        std::string Describe(bool deferred, ui4 width, ui4 height)
        {
            const auto _steps = Compile(deferred);
            if (_steps.empty() || !width || !height)
            {
                return "No active graph. Enable the graph and check its required inputs.";
            }

            std::ostringstream _text;
            size_t _images = 0;
            for (size_t i = 0; i < _steps.size(); ++i)
            {
                const auto& _step = _steps[i];
                const auto _size = _step.size.Resolve(width, height);
                const auto* _kind = _step.kind == PassKind::Compute ? "Compute"
                                  : _step.kind == PassKind::Raster  ? "Raster"
                                                                       : "Auto";
                _text << i + 1 << ". " << _step.name << "  [" << _kind << "]  " << _size.width << " x "
                      << _size.height << "\n    Inputs:";
                for (ui4 j = 0; j < _step.sources.size(); ++j)
                {
                    if (_step.bindings & (1u << j))
                    {
                        _text << "  t" << j << "=";
                        if (_step.sources[j])
                        {
                            _text << "#" << _step.sources[j];
                        }
                        else
                        {
                            _text << "Scene";
                        }
                    }
                }
                if (!_step.bindings)
                {
                    _text << " none";
                }
                if (i + 1 == _steps.size())
                {
                    _text << "    -> Result\n";
                }
                else
                {
                    _images += _step.owner == i;
                    _text << "    -> Image " << _step.owner + 1 << "    Last read: #" << _step.lastUse + 1
                          << "\n\n";
                }
            }
            _text << "\n" << _steps.size() - 1 << " intermediate textures / " << _images << " Vulkan images";
            return _text.str();
        }
#endif

    private:
        struct Writer
        {
            Target target;
            TargetSize size;
            TargetFormat format = TargetFormat::RGBA16Float;
            PostPass pass{};
            std::array<Target, 3> inputs{};
            size_t slot = 0;
            PassKind kind = PassKind::Automatic;
#ifdef _DEBUG
            std::string name;
            ui4 bindings = 0;
#endif
        };

        template <PassKind Kind, class Setup>
        void Declare([[maybe_unused]] std::string_view name, PostShader shader, Setup&& setup)
        {
            PassBuilder<Kind> _builder;
            _builder.m_pass.shader = shader;
            std::forward<Setup>(setup)(_builder);
            if (_builder.m_output == Target::Scene)
            {
                throw std::invalid_argument("Graph pass has no output");
            }
            auto& _node = m_nodes[Find(_builder.m_output)];
            if (Kind == PassKind::Compute && _node.format != TargetFormat::RGBA16Float)
            {
                throw std::invalid_argument("Compute output must be RGBA16Float");
            }
            AddPass(_builder.m_output, _builder.m_pass, _builder.m_inputs);
            _node.kind = Kind;
#ifdef _DEBUG
            _node.name = name;
            _node.bindings = _builder.m_bindings;
#endif
        }

        void PlanTextures()
        {
            for (size_t i = 0; i < m_steps.size(); ++i)
            {
                auto& _step = m_steps[i];
                _step.owner = i;
                _step.lastUse = i;
                for (auto source : _step.sources)
                {
                    if (source)
                    {
                        m_steps[source - 1].lastUse = i;
                    }
                }
            }

            // NOTE: A texture read by this pass must survive through the end of its write.
            // Result always uses the external HDR scratch image.
            std::vector<size_t> _live;
            for (size_t i = 0; i + 1 < m_steps.size(); ++i)
            {
                auto& _step = m_steps[i];
                if (_step.kind == PassKind::Automatic)
                {
                    continue;
                }

                for (auto& index : _live)
                {
                    const auto& _previous = m_steps[index];
                    if (_previous.lastUse < i && _previous.kind == _step.kind &&
                        _previous.size == _step.size && _previous.format == _step.format)
                    {
                        _step.owner = _previous.owner;
                        index = i;
                        break;
                    }
                }
                if (_step.owner == i)
                {
                    _live.push_back(i);
                }
            }
        }

        size_t Find(Target target) const
        {
            for (size_t i = 0; i < m_nodes.size(); ++i)
            {
                if (m_nodes[i].target == target)
                {
                    return i;
                }
            }
            throw std::invalid_argument("Unknown or read-only render target");
        }

        void Build()
        {
            // NOTE: Traverse only the dependency closure of Result and emit producers before consumers.
            struct Visit
            {
                size_t node;
                size_t next = 0;
                std::array<size_t, 3> sources{};
            };
            std::vector<Visit> _stack{ { 0 } };
            std::vector<size_t> _slots(m_nodes.size());
            _slots[0] = SIZE_MAX;
            m_steps.clear();
            m_needsGeometry = false;
            while (!_stack.empty())
            {
                auto& _visit = _stack.back();
                const auto& _node = m_nodes[_visit.node];
                if (_node.pass.shader == PostShader::Invalid)
                {
                    throw std::invalid_argument("Missing render target writer");
                }
                if (_visit.next == _node.inputs.size())
                {
                    m_steps.push_back({ _node.pass, _node.size, _node.format, _visit.sources });
                    m_steps.back().kind = _node.kind;
#ifdef _DEBUG
                    m_steps.back().name = _node.name;
                    m_steps.back().bindings = _node.bindings;
#endif
                    m_needsGeometry |= _node.pass.input == PostInput::RequireGBuffer;
                    _slots[_visit.node] = m_steps.size();
                    _stack.pop_back();
                    continue;
                }

                const auto _source = _node.inputs[_visit.next];
                if (_source == Target::Scene)
                {
                    ++_visit.next;
                    continue;
                }
                const size_t _producer = Find(_source);
                if (_slots[_producer] == SIZE_MAX)
                {
                    throw std::invalid_argument("Render graph cycle");
                }
                if (!_slots[_producer])
                {
                    _slots[_producer] = SIZE_MAX;
                    _stack.push_back({ _producer });
                    continue;
                }
                _visit.sources[_visit.next++] = _slots[_producer];
            }
            for (size_t i = 0; i < m_nodes.size(); ++i)
            {
                m_nodes[i].slot = _slots[i];
            }
            PlanTextures();
            m_dirty = false;
        }

        std::vector<Writer> m_nodes{ { Target::Result, {} } };
        std::vector<Step> m_steps;
        bool m_enabled = true;
        bool m_dirty = true;
        bool m_needsGeometry = false;
    };
}
