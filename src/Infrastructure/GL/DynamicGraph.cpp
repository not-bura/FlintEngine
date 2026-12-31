#include "DynamicGraph.h"
#include "Domain/Collections/Span.hpp"
#include "Domain/Std/Streams.h"
#include "Domain/Std/Thread.h"

namespace FlintEngine::RenderGraph
{
    TextureHandle DynamicGraph::CreateTexture(TextureDesc desc)
    {
        return CreateTarget(desc.size, desc.format);
    }

    Target DynamicGraph::CreateTarget(TargetSize size, TargetFormat format)
    {
        if (!size.IsValid())
        {
            throw FlintStd::invalid_argument("Use fixed dimensions or a scene divisor");
        }
        static FlintStd::atomic<ui8> _next{ 2 };
        const auto _id = Target(_next.fetch_add(1, FlintStd::memory_order_relaxed));
        m_nodes.push_back({ _id, size, format });
        m_dirty = true;
        return _id;
    }

    void DynamicGraph::AddPass(Target output, PostPass pass, FlintEngine::Array<Target, 3> inputs)
    {
        auto& _node = m_nodes[Find(output)];
        if (_node.pass.shader != PostShader::Invalid || pass.shader == PostShader::Invalid)
        {
            throw FlintStd::invalid_argument("Expected one valid writer per target");
        }
        for (auto input : inputs)
        {
            if (input == Target::Result || input == output)
            {
                throw FlintStd::invalid_argument("Cannot sample the output of this pass");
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

    void DynamicGraph::SetParameters(Target output, float x, float y, float z, float w)
    {
        auto& _node = m_nodes[Find(output)];
        if (_node.pass.shader == PostShader::Invalid)
        {
            throw FlintStd::invalid_argument("Missing render target writer");
        }
        _node.pass = { _node.pass.shader, { x, y, z, w }, _node.pass.input };
        if (!m_dirty && _node.slot)
        {
            m_steps[_node.slot - 1].pass = _node.pass;
        }
    }

    void DynamicGraph::RemovePass(Target output)
    {
        m_nodes[Find(output)].pass = {};
        m_dirty = true;
    }

    void DynamicGraph::Clear()
    {
        m_nodes.resize(1);
        RemovePass(Target::Result);
    }

    void DynamicGraph::SetEnabled(bool enabled) noexcept
    {
        m_enabled = enabled;
    }

    Span<const DynamicGraph::Step> DynamicGraph::Compile(bool deferred)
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
    UTF8String DynamicGraph::Describe(bool deferred, ui4 width, ui4 height)
    {
        const auto _steps = Compile(deferred);
        if (_steps.empty() || !width || !height)
        {
            return "No active graph. Enable the graph and check its required inputs.";
        }

        FlintStd::ostringstream _text;
        ::size _images = 0;
        for (::size i = 0; i < _steps.size(); ++i)
        {
            const auto& _step = _steps[i];
            const auto _size = _step.size.Resolve(width, height);
            const auto* _kind = _step.kind == PassKind::Compute  ? "Compute"
                                : _step.kind == PassKind::Raster ? "Raster"
                                                                 : "Auto";
            _text << i + 1 << ". " << _step.name << "  [" << _kind << "]  " << _size.width << " x " << _size.height
                  << "\n    Inputs:";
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
                _text << "    -> Image " << _step.owner + 1 << "    Last read: #" << _step.lastUse + 1 << "\n\n";
            }
        }
        _text << "\n" << _steps.size() - 1 << " intermediate textures / " << _images << " Vulkan images";
        return FlintStd::FromNativeString(_text.str());
    }
#endif

    void DynamicGraph::PlanTextures()
    {
        for (::size i = 0; i < m_steps.size(); ++i)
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
        FlintEngine::List<::size> _live;
        for (::size i = 0; i + 1 < m_steps.size(); ++i)
        {
            auto& _step = m_steps[i];
            if (_step.kind == PassKind::Automatic)
            {
                continue;
            }

            for (auto& index : _live)
            {
                const auto& _previous = m_steps[index];
                if (_previous.lastUse < i && _previous.kind == _step.kind && _previous.size == _step.size &&
                    _previous.format == _step.format)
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

    ::size DynamicGraph::Find(Target target) const
    {
        for (::size i = 0; i < m_nodes.size(); ++i)
        {
            if (m_nodes[i].target == target)
            {
                return i;
            }
        }
        throw FlintStd::invalid_argument("Unknown or read-only render target");
    }

    void DynamicGraph::Build()
    {
        // NOTE: Traverse only the dependency closure of Result and emit producers before consumers.
        struct Visit
        {
            ::size node;
            ::size next = 0;
            FlintEngine::Array<::size, 3> sources = decltype(sources)::Filled(0);
        };
        FlintEngine::List<Visit> _stack{ { 0 } };
        auto _slots = FlintEngine::List<::size>::WithSize(m_nodes.size());
        _slots[0] = SIZE_MAX;
        m_steps.clear();
        m_needsGeometry = false;
        while (!_stack.empty())
        {
            auto& _visit = _stack.back();
            const auto& _node = m_nodes[_visit.node];
            if (_node.pass.shader == PostShader::Invalid)
            {
                throw FlintStd::invalid_argument("Missing render target writer");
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
            const ::size _producer = Find(_source);
            if (_slots[_producer] == SIZE_MAX)
            {
                throw FlintStd::invalid_argument("Render graph cycle");
            }
            if (!_slots[_producer])
            {
                _slots[_producer] = SIZE_MAX;
                _stack.push_back({ _producer });
                continue;
            }
            _visit.sources[_visit.next++] = _slots[_producer];
        }
        for (::size i = 0; i < m_nodes.size(); ++i)
        {
            m_nodes[i].slot = _slots[i];
        }
        PlanTextures();
        m_dirty = false;
    }
}
