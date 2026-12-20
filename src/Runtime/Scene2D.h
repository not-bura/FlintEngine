#pragma once
#include "Domain/Math/Matrix3x3.h"
#include "WorldTransforms.h"
#include "Shape2D.h"
#include "Domain/Color/Color.h"
#include <optional>
#include <span>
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
        std::vector<Instance> m_instances;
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
        explicit Scene2D(std::span<const SceneObject> objects);
        void Sync(std::span<const SceneObject> objects, const WorldTransforms& transforms);
        void Update(std::span<const SceneObject> objects);
        size Count() const
        {
            return m_instances.size();
        }
        std::optional<size> Pick(si4 x, si4 y, si4 width, si4 height) const;
        void Draw(Renderer2D& draw, si4 width, si4 height, std::span<const Color01> palette = {}) const;
    };
}
