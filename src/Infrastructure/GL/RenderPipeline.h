#pragma once
#include "RenderContext.h"
#include "Renderer2D.h"
#include "Renderer3D.h"
#include <functional>
#include <initializer_list>
#include <utility>

namespace FlintEngine
{
    class RenderPipeline
    {
    public:
        using Pass3D = std::function<void(Renderer3D&)>;
        using Pass2D = std::function<void(Renderer2D&)>;

        explicit RenderPipeline(std::initializer_list<Pass2D> passes)
            : RenderPipeline(passes, {})
        {
        }

        RenderPipeline(std::initializer_list<Pass2D> scene, std::initializer_list<Pass2D> overlays)
            : m_passes(scene)
            , m_batches(scene.size() + overlays.size())
            , m_sceneCount(scene.size())
        {
            m_passes.insert(m_passes.end(), overlays);
        }

        void SetOpaquePass(Pass3D pass)
        {
            m_opaque = std::move(pass);
        }

        bool Render(RenderContext& context, Color01 background, CompositeEffect effect = CompositeEffect::Copy)
        {
            m_meshes.Clear();
            if (m_opaque)
            {
                m_opaque(m_meshes);
            }

            // NOTE: Retain each pass's vertex and index capacity across frames.
            for (std::size_t i = 0; i < m_passes.size(); ++i)
            {
                auto& _batch = m_batches[i];
                _batch.Clear();
                m_passes[i](_batch);
            }

            const std::span<const Renderer2D> _passes(m_batches);
            return context.Render(background, _passes.first(m_sceneCount), effect, _passes.subspan(m_sceneCount),
                                  &m_meshes);
        }

    private:
        Pass3D m_opaque;
        Renderer3D m_meshes;
        std::vector<Pass2D> m_passes;
        std::vector<Renderer2D> m_batches;
        std::size_t m_sceneCount;
    };
}
