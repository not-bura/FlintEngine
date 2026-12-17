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
        ui4 m_width = 0;
        ui4 m_height = 0;
        ui4 m_divisor = 1;

        constexpr bool operator==(const TargetSize&) const = default;

        constexpr bool IsValid() const noexcept
        {
            return m_width && m_height ? m_divisor == 1 : !m_width && !m_height && m_divisor;
        }

        constexpr TargetSize Resolve(ui4 width, ui4 height) const noexcept
        {
            if (m_width)
            {
                return *this;
            }
            return { 1 + (width - 1) / m_divisor, 1 + (height - 1) / m_divisor };
        }
    };

    using TextureHandle = Target;

    struct TextureDesc
    {
        TargetSize m_size;
        TargetFormat m_format = TargetFormat::RGBA16Float;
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
            m_pass.m_input = PostInput::RequireGBuffer;
        }

        void SetParameters(float x, float y = 0.f, float z = 0.f, float w = 0.f)
        {
            m_pass = { m_pass.m_shader, { x, y, z, w }, m_pass.m_input };
        }
    };

    class DynamicGraph
    {
    public:
        struct Step
        {
            PostPass m_pass{};
            TargetSize m_size;
            TargetFormat m_format;
            // NOTE: Zero selects the original scene. Other indices refer to earlier steps plus one.
            std::array<size_t, 3> m_sources{};
            PassKind m_kind = PassKind::Automatic;
            size_t m_lastUse = 0;
            size_t m_owner = 0;
#ifdef _DEBUG
            std::string m_name;
            ui4 m_bindings = 0;
#endif
        };

        TextureHandle CreateTexture(TextureDesc desc = {})
        {
            return CreateTarget(desc.m_size, desc.m_format);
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
            if (_node.m_pass.m_shader != PostShader::Invalid || pass.m_shader == PostShader::Invalid)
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
            _node.m_kind = PassKind::Automatic;
#ifdef _DEBUG
            _node.m_name.clear();
            _node.m_bindings = 7;
#endif
            _node.m_inputs = inputs;
            _node.m_pass = pass;
            m_dirty = true;
        }

        void SetParameters(Target output, float x, float y = 0.f, float z = 0.f, float w = 0.f)
        {
            auto& _node = m_nodes[Find(output)];
            if (_node.m_pass.m_shader == PostShader::Invalid)
            {
                throw std::invalid_argument("Missing render target writer");
            }
            _node.m_pass = { _node.m_pass.m_shader, { x, y, z, w }, _node.m_pass.m_input };
            if (!m_dirty && _node.m_slot)
            {
                m_steps[_node.m_slot - 1].m_pass = _node.m_pass;
            }
        }

        void RemovePass(Target output)
        {
            m_nodes[Find(output)].m_pass = {};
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
            if (!m_enabled || m_nodes.front().m_pass.m_shader == PostShader::Invalid)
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
                const auto _size = _step.m_size.Resolve(width, height);
                const auto* _kind = _step.m_kind == PassKind::Compute ? "Compute"
                                  : _step.m_kind == PassKind::Raster  ? "Raster"
                                                                       : "Auto";
                _text << i + 1 << ". " << _step.m_name << "  [" << _kind << "]  " << _size.m_width << " x "
                      << _size.m_height << "\n    Inputs:";
                for (ui4 j = 0; j < _step.m_sources.size(); ++j)
                {
                    if (_step.m_bindings & (1u << j))
                    {
                        _text << "  t" << j << "=";
                        if (_step.m_sources[j])
                        {
                            _text << "#" << _step.m_sources[j];
                        }
                        else
                        {
                            _text << "Scene";
                        }
                    }
                }
                if (!_step.m_bindings)
                {
                    _text << " none";
                }
                if (i + 1 == _steps.size())
                {
                    _text << "    -> Result\n";
                }
                else
                {
                    _images += _step.m_owner == i;
                    _text << "    -> Image " << _step.m_owner + 1 << "    Last read: #" << _step.m_lastUse + 1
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
            Target m_target;
            TargetSize m_size;
            TargetFormat m_format = TargetFormat::RGBA16Float;
            PostPass m_pass{};
            std::array<Target, 3> m_inputs{};
            size_t m_slot = 0;
            PassKind m_kind = PassKind::Automatic;
#ifdef _DEBUG
            std::string m_name;
            ui4 m_bindings = 0;
#endif
        };

        template <PassKind Kind, class Setup>
        void Declare([[maybe_unused]] std::string_view name, PostShader shader, Setup&& setup)
        {
            PassBuilder<Kind> _builder;
            _builder.m_pass.m_shader = shader;
            std::forward<Setup>(setup)(_builder);
            if (_builder.m_output == Target::Scene)
            {
                throw std::invalid_argument("Graph pass has no output");
            }
            auto& _node = m_nodes[Find(_builder.m_output)];
            if (Kind == PassKind::Compute && _node.m_format != TargetFormat::RGBA16Float)
            {
                throw std::invalid_argument("Compute output must be RGBA16Float");
            }
            AddPass(_builder.m_output, _builder.m_pass, _builder.m_inputs);
            _node.m_kind = Kind;
#ifdef _DEBUG
            _node.m_name = name;
            _node.m_bindings = _builder.m_bindings;
#endif
        }

        void PlanTextures()
        {
            for (size_t i = 0; i < m_steps.size(); ++i)
            {
                auto& _step = m_steps[i];
                _step.m_owner = i;
                _step.m_lastUse = i;
                for (auto source : _step.m_sources)
                {
                    if (source)
                    {
                        m_steps[source - 1].m_lastUse = i;
                    }
                }
            }

            // NOTE: A texture read by this pass must survive through the end of its write.
            // Result always uses the external HDR scratch image.
            std::vector<size_t> _live;
            for (size_t i = 0; i + 1 < m_steps.size(); ++i)
            {
                auto& _step = m_steps[i];
                if (_step.m_kind == PassKind::Automatic)
                {
                    continue;
                }

                for (auto& index : _live)
                {
                    const auto& _previous = m_steps[index];
                    if (_previous.m_lastUse < i && _previous.m_kind == _step.m_kind &&
                        _previous.m_size == _step.m_size && _previous.m_format == _step.m_format)
                    {
                        _step.m_owner = _previous.m_owner;
                        index = i;
                        break;
                    }
                }
                if (_step.m_owner == i)
                {
                    _live.push_back(i);
                }
            }
        }

        size_t Find(Target target) const
        {
            for (size_t i = 0; i < m_nodes.size(); ++i)
            {
                if (m_nodes[i].m_target == target)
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
                size_t m_node;
                size_t m_next = 0;
                std::array<size_t, 3> m_sources{};
            };
            std::vector<Visit> _stack{ { 0 } };
            std::vector<size_t> _slots(m_nodes.size());
            _slots[0] = SIZE_MAX;
            m_steps.clear();
            m_needsGeometry = false;
            while (!_stack.empty())
            {
                auto& _visit = _stack.back();
                const auto& _node = m_nodes[_visit.m_node];
                if (_node.m_pass.m_shader == PostShader::Invalid)
                {
                    throw std::invalid_argument("Missing render target writer");
                }
                if (_visit.m_next == _node.m_inputs.size())
                {
                    m_steps.push_back({ _node.m_pass, _node.m_size, _node.m_format, _visit.m_sources });
                    m_steps.back().m_kind = _node.m_kind;
#ifdef _DEBUG
                    m_steps.back().m_name = _node.m_name;
                    m_steps.back().m_bindings = _node.m_bindings;
#endif
                    m_needsGeometry |= _node.m_pass.m_input == PostInput::RequireGBuffer;
                    _slots[_visit.m_node] = m_steps.size();
                    _stack.pop_back();
                    continue;
                }

                const auto _source = _node.m_inputs[_visit.m_next];
                if (_source == Target::Scene)
                {
                    ++_visit.m_next;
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
                _visit.m_sources[_visit.m_next++] = _slots[_producer];
            }
            for (size_t i = 0; i < m_nodes.size(); ++i)
            {
                m_nodes[i].m_slot = _slots[i];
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
