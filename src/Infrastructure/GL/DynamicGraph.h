#pragma once
#include "Domain/Collections/Span.hpp"

#include "Domain/Type.h"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Text.h"

#include "RenderContext.h"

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

        constexpr bool operator == (const TargetSize&) const = default;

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
        FlintEngine::Array<Target, 3> m_inputs = decltype(m_inputs)::Filled(Target::Scene);
        Target m_output = Target::Scene;
        PostPass m_pass{ PostShader::Invalid };
        ui4 m_bindings = 0;
        void Output(Target texture)
        {
            if (texture == Target::Scene || m_output != Target::Scene)
            {
                throw FlintStd::invalid_argument("Expected one writable graph texture");
            }
            m_output = texture;
        }

    public:
        void UseTexture(TextureHandle texture, ui4 binding = 0)
        {
            if (binding >= m_inputs.size() || (m_bindings & (1u << binding)))
            {
                throw FlintStd::invalid_argument("Invalid or duplicate graph texture binding");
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
            PostPass pass{ PostShader::Invalid };
            TargetSize size;
            TargetFormat format;
            // NOTE: Zero selects the original scene. Other indices refer to earlier steps plus one.
            FlintEngine::Array<::size, 3> sources = decltype(sources)::Filled(0);
            PassKind kind = PassKind::Automatic;
            ::size lastUse = 0;
            ::size owner = 0;
#ifdef _DEBUG
            UTF8String name;
            ui4 bindings = 0;
#endif
        };

        TextureHandle CreateTexture(TextureDesc desc = {});

        template <class Setup>
        void AddRasterPass(UTF8StringView name, PostShader shader, Setup&& setup)
        {
            Declare<PassKind::Raster>(name, shader, FlintStd::forward<Setup>(setup));
        }

        template <class Setup>
        void AddComputePass(UTF8StringView name, PostShader shader, Setup&& setup)
        {
            Declare<PassKind::Compute>(name, shader, FlintStd::forward<Setup>(setup));
        }

        // NOTE: Keep the current graph intact until the replacement compiles.
        template <class RecordPasses>
        void Record(RecordPasses&& record)
        {
            DynamicGraph _next;
            FlintStd::forward<RecordPasses>(record)(_next);
            _next.Build();
            _next.m_enabled = m_enabled;
            *this = FlintStd::move(_next);
        }

        Target CreateTarget(TargetSize size = {}, TargetFormat format = TargetFormat::RGBA16Float);
        void AddPass(Target output, PostPass pass, FlintEngine::Array<Target, 3> inputs = {});
        void SetParameters(Target output, float x, float y = 0.f, float z = 0.f, float w = 0.f);
        void RemovePass(Target output);
        void Clear();
        void SetEnabled(bool enabled) noexcept;

        Span<const Step> Compile(bool deferred);

#ifdef _DEBUG
        UTF8String Describe(bool deferred, ui4 width, ui4 height);
#endif

    private:
        struct Writer
        {
            Target target;
            TargetSize size;
            TargetFormat format = TargetFormat::RGBA16Float;
            PostPass pass{ PostShader::Invalid };
            FlintEngine::Array<Target, 3> inputs = decltype(inputs)::Filled(Target::Scene);
            ::size slot = 0;
            PassKind kind = PassKind::Automatic;
#ifdef _DEBUG
            UTF8String name;
            ui4 bindings = 0;
#endif
        };

        template <PassKind Kind, class Setup>
        void Declare([[maybe_unused]] UTF8StringView name, PostShader shader, Setup&& setup)
        {
            PassBuilder<Kind> _builder;
            _builder.m_pass.shader = shader;
            FlintStd::forward<Setup>(setup)(_builder);
            if (_builder.m_output == Target::Scene)
            {
                throw FlintStd::invalid_argument("Graph pass has no output");
            }
            auto& _node = m_nodes[Find(_builder.m_output)];
            if (Kind == PassKind::Compute && _node.format != TargetFormat::RGBA16Float)
            {
                throw FlintStd::invalid_argument("Compute output must be RGBA16Float");
            }
            AddPass(_builder.m_output, _builder.m_pass, _builder.m_inputs);
            _node.kind = Kind;
#ifdef _DEBUG
            _node.name = UTF8String(name);
            _node.bindings = _builder.m_bindings;
#endif
        }

        void PlanTextures();

        ::size Find(Target target) const;
        void Build();

        FlintEngine::List<Writer> m_nodes{ { Target::Result, {} } };
        FlintEngine::List<Step> m_steps;
        bool m_enabled = true;
        bool m_dirty = true;
        bool m_needsGeometry = false;
    };
}
