#pragma once

#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"

#include "Domain/Type.h"
#include <array>

namespace FlintEngine::RenderGraph
{
    enum class Pass
    {
        PathTrace,
        ShadowMap,
        Scene,
        Geometry,
        Lighting,
        PostProcess,
        BloomHorizontal,
        BloomVertical,
        Composite,
        Present
    };

    enum Image : ui4
    {
        SceneColor = 1,
        Depth = 2,
        Multisample = 4,
        Albedo = 8,
        Normal = 16,
        BackBuffer = 32,
        Shadow = 64,
        Bright = 128,
        Glow = 256
    };

    struct Node
    {
        Pass pass;
        ui4 reads;
        ui4 writes;
    };

    struct Plan
    {
        FlintEngine::Array<Node, 8> steps = decltype(steps)::Filled(Node{ Pass::PathTrace, 0, 0 });
        ui4 count = 0;
    };

    // NOTE: Each transient image has a single writer. Further readers share the first read transition.
    template <::size N> constexpr Plan Compile(const FlintEngine::Array<Node, N>& nodes)
    {
        Plan _plan;
        static_assert(N <= _plan.steps.size());
        ui4 _written = 0;
        ui4 _sampled = 0;
        ui4 _done = 0;
        while (_plan.count < N)
        {
            const auto _before = _done;
            for (ui4 i = 0; i < N; ++i)
            {
                auto _node = nodes[i];
                if ((_done & (1u << i)) || (_node.reads & ~_written))
                {
                    continue;
                }

                if ((_written & _node.writes) || (_node.reads & Multisample) ||
                    ((_node.reads | _node.writes) &
                     ~ui4(SceneColor | Depth | Multisample | Albedo | Normal | BackBuffer | Shadow | Bright | Glow)))
                {
                    return {};
                }

                _written |= _node.writes;
                _node.reads &= ~_sampled;
                _sampled |= _node.reads;
                _plan.steps[_plan.count++] = _node;
                _done |= 1u << i;
            }

            if (_before == _done)
            {
                return {};
            }
        }
        return _plan;
    }

    // NOTE: Move the first scene read transition to the HDR chain. Its internal images alternate locally.
    constexpr Plan WithPost(Plan plan)
    {
        if (plan.count >= plan.steps.size())
        {
            return {};
        }
        for (ui4 i = 0; i < plan.count; ++i)
        {
            if (plan.steps[i].reads & SceneColor)
            {
                for (ui4 j = plan.count; j > i; --j)
                {
                    plan.steps[j] = plan.steps[j - 1];
                }
                plan.steps[i] = { Pass::PostProcess, SceneColor, 0 };
                plan.steps[i + 1].reads &= ~ui4(SceneColor);
                ++plan.count;
                return plan;
            }
        }
        return {};
    }

    consteval Plan Build(bool opaque, bool deferred, bool msaa, bool shadows = false, bool bloom = false,
                         bool trace = false)
    {
        const auto _finish = [bloom](auto... passes)
        {
            constexpr Node PRESENT{ Pass::Present, BackBuffer, 0 };
            const Node _composite{ Pass::Composite, SceneColor | (bloom ? Glow : 0u), BackBuffer };
            if (bloom)
            {
                constexpr Node HORIZONTAL{ Pass::BloomHorizontal, SceneColor, Bright };
                constexpr Node VERTICAL{ Pass::BloomVertical, Bright, Glow };
                return Compile(FlintEngine::Array{ PRESENT, _composite, VERTICAL, HORIZONTAL, passes... });
            }
            return Compile(FlintEngine::Array{ PRESENT, _composite, passes... });
        };
        const ui4 _input = shadows ? Shadow : 0u;
        constexpr Node SHADOW{ Pass::ShadowMap, 0, Shadow };
        Plan _plan;
        if (trace)
        {
            _plan = _finish(Node{ Pass::PathTrace, 0, SceneColor });
        }
        else if (deferred)
        {
            const Node _lighting{ Pass::Lighting, Albedo | Normal | Depth | _input, SceneColor };
            constexpr Node GEOMETRY{ Pass::Geometry, 0, Albedo | Normal | Depth };
            _plan = shadows ? _finish(_lighting, SHADOW, GEOMETRY) : _finish(_lighting, GEOMETRY);
        }
        else
        {
            const ui4 _targets = SceneColor | (opaque ? Depth : 0u) | (msaa ? Multisample : 0u);
            const Node _scene{ Pass::Scene, _input, _targets };
            _plan = shadows ? _finish(_scene, SHADOW) : _finish(_scene);
        }

        if (!_plan.count)
        {
            throw "Invalid render graph";
        }
        return _plan;
    }

    inline constexpr Plan TRACE_PLANS[]{ Build(false, false, false, false, false, true),
                                        Build(false, false, false, false, true, true) };
    inline constexpr Plan DEFERRED_PLANS[]{ Build(true, true, false), Build(true, true, false, true) };
    inline constexpr Plan FORWARD_PLANS[3][2] = { { Build(false, false, false), Build(false, false, true) },
                                                 { Build(true, false, false), Build(true, false, true) },
                                                 { Build(true, false, false, true), Build(true, false, true, true) } };

    inline constexpr Plan DEFERRED_BLOOM[]{ Build(true, true, false, false, true),
                                           Build(true, true, false, true, true) };
    inline constexpr Plan FORWARD_BLOOM[3][2] = {
        { Build(false, false, false, false, true), Build(false, false, true, false, true) },
        { Build(true, false, false, false, true), Build(true, false, true, false, true) },
        { Build(true, false, false, true, true), Build(true, false, true, true, true) }
    };

    constexpr const Plan& Select(bool opaque, bool deferred, bool msaa, bool shadows, bool bloom = false)
    {
        if (opaque && deferred)
        {
            return bloom ? DEFERRED_BLOOM[shadows] : DEFERRED_PLANS[shadows];
        }

        const ui4 _index = !opaque ? 0 : shadows ? 2 : 1;
        return bloom ? FORWARD_BLOOM[_index][msaa] : FORWARD_PLANS[_index][msaa];
    }
}
