#pragma once
#include "Domain/Collections/Span.hpp"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Values.h"

#include "Domain/Math/Matrix3x3.h"
#include "Domain/Scene/WorldTransforms.h"
#include "Domain/Scene/Shape2D.h"
#include "Domain/Color/Color.h"
#include <optional>
#include <vector>

namespace FlintEngine
{
    class Renderer2D;
}

namespace FlintEngine::Runtime
{
    class Scene2D
    {
    private:
        struct Instance
        {
            ui4 owner;
            Shape shape;
            ui4 slot;
            Matrix3x3 model;
        };
        WorldTransforms m_transforms;
        FlintEngine::List<Instance> m_instances;
        Matrix3x3 m_camera;
        Matrix3x3 View(si4 width, si4 height) const;

    public:
        template<class Visitor>
        void VisitShapes(si4 width, si4 height, Visitor visit) const
        {
            const auto _view = View(width, height);
            for (const auto& instance : m_instances)
            {
                visit(instance.shape, instance.slot, _view * instance.model);
            }
        }

        Scene2D() = default;
        explicit Scene2D(Span<const SceneObject> objects);
        void Sync(Span<const SceneObject> objects, const WorldTransforms& transforms);
        void Update(Span<const SceneObject> objects);
        size Count() const
        {
            return m_instances.size();
        }
        FlintStd::optional<size> Pick(si4 x, si4 y, si4 width, si4 height) const;
        void Draw(Renderer2D& draw, si4 width, si4 height, Span<const Color01> palette = {}) const;
    };
}
