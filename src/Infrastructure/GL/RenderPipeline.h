#include "Domain/Type.h"
#include "Domain/Collections/Span.hpp"
#pragma once
#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Values.h"

#include "DynamicGraph.h"
#include "Renderer2D.h"
#include "Renderer3D.h"
#include <algorithm>
#include <functional>
#include <initializer_list>
#include <utility>

namespace FlintEngine
{
    class RenderPipeline
    {
    public:
        using Pass3D = FlintStd::function<void(Renderer3D&)>;
        using Pass2D = FlintStd::function<void(Renderer2D&)>;

        explicit RenderPipeline(FlintStd::initializer_list<Pass2D> passes)
            : RenderPipeline(passes, {})
        {
        }

        RenderPipeline(FlintStd::initializer_list<Pass2D> scene, FlintStd::initializer_list<Pass2D> overlays)
            : m_passes(scene)
            , m_batches(FlintEngine::List<Renderer2D>::WithSize(scene.size() + overlays.size()))
            , m_sceneCount(scene.size())
        {
            m_passes.insert(m_passes.end(), overlays);
        }

        RenderGraph::DynamicGraph& Graph() noexcept
        {
            return m_graph;
        }

        void SetOpaquePass(Pass3D pass)
        {
            CheckIdle();
            m_opaque = FlintStd::move(pass);
        }

        enum class Event
        {
            BeforeScene,
            AfterScene,
            BeforeBloom
        };

        enum class PassId : ui8
        {
            Invalid = 0
        };

        PassId AddPass(Event event, Pass3D pass, si4 order = 0)
        {
            if (!pass || (event != Event::BeforeScene && event != Event::AfterScene))
            {
                throw FlintStd::invalid_argument("Expected a 3D scene callback");
            }
            return Insert({ event, order, FlintStd::move(pass), {} });
        }

        PassId AddPostPass(PostPass pass, si4 order = 0)
        {
            if (pass.shader == PostShader::Invalid)
            {
                throw FlintStd::invalid_argument("Expected a post shader");
            }
            return Insert({ Event::BeforeBloom, order, {}, pass });
        }

        bool SetEnabled(PassId id, bool enabled)
        {
            for (auto& entry : m_entries)
            {
                if (entry.id == id)
                {
                    entry.enabled = enabled;
                    return true;
                }
            }
            return false;
        }

        bool SetPostParameters(PassId id, float x, float y = 0.f, float z = 0.f, float w = 0.f)
        {
            for (auto& entry : m_entries)
            {
                if (entry.id == id && entry.event == Event::BeforeBloom)
                {
                    entry.post = { entry.post.shader, { x, y, z, w }, entry.post.input };
                    return true;
                }
            }
            return false;
        }

        bool RemovePass(PassId id)
        {
            CheckIdle();
            return FlintStd::erase_if(m_entries, [id](const Entry& entry) { return entry.id == id; }) != 0;
        }

        bool Render(RenderContext& context, Color01 background, CompositeEffect effect = CompositeEffect::Copy,
                    const TraceScene* trace = nullptr)
        {
            CheckIdle();
            struct Guard
            {
                bool& busy;
                ~Guard()
                {
                    busy = false;
                }
            };
            m_busy = true;
            const Guard _guard{ m_busy };
            // NOTE: Disabling a feature must also remove its camera and lighting overrides.
            m_meshes.Clear();
            m_meshes.filter = {};
            m_meshes.camera = {};
            m_meshes.lighting = {};
            m_meshes.studioIntensity = 0.f;
            Run(Event::BeforeScene);
            if (m_opaque)
            {
                m_opaque(m_meshes);
            }

            Run(Event::AfterScene);
            m_post.clear();
            for (const auto& entry : m_entries)
            {
                if (entry.enabled && entry.event == Event::BeforeBloom)
                {
                    m_post.push_back(entry.post);
                }
            }

            // NOTE: Retain each pass's vertex and index capacity across frames.
            for (::size i = 0; i < m_passes.size(); ++i)
            {
                auto& _batch = m_batches[i];
                _batch.Clear();
                m_passes[i](_batch);
            }

            const Span<const Renderer2D> _passes(m_batches);
            return context.Render(background, _passes.first(m_sceneCount), effect, _passes.subspan(m_sceneCount),
                                  &m_meshes, trace, m_post, &m_graph);
        }

    private:
        struct Entry
        {
            Event event;
            si4 order;
            Pass3D callback;
            PostPass post;
            PassId id = PassId::Invalid;
            bool enabled = true;
        };

        void CheckIdle() const
        {
            if (m_busy)
            {
                throw FlintStd::logic_error("Edit pipeline structure between frames");
            }
        }

        PassId Insert(Entry entry)
        {
            CheckIdle();
            const auto _id = static_cast<PassId>(++m_next);
            entry.id = _id;
            const auto _at = FlintStd::upper_bound(m_entries.begin(), m_entries.end(), entry.order,
                                              [](si4 order, const Entry& item) { return order < item.order; });
            m_entries.insert(_at, FlintStd::move(entry));
            return _id;
        }

        void Run(Event event)
        {
            for (const auto& entry : m_entries)
            {
                if (entry.enabled && entry.event == event)
                {
                    entry.callback(m_meshes);
                }
            }
        }

        RenderGraph::DynamicGraph m_graph;
        bool m_busy = false;
        ui8 m_next = 0;
        FlintEngine::List<Entry> m_entries;
        FlintEngine::List<PostPass> m_post;
        Pass3D m_opaque;
        Renderer3D m_meshes;
        FlintEngine::List<Pass2D> m_passes;
        FlintEngine::List<Renderer2D> m_batches;
        ::size m_sceneCount;
    };
}
