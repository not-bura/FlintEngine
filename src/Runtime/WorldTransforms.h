#pragma once
#include "Domain/Math/Matrix4x4.h"
#include "Domain/Scene/SceneObject.h"
#include <span>

namespace FlintEngine::Runtime
{
    class WorldTransforms
    {
    private:
        struct Node
        {
            Transform local;
            Matrix4x4 world;
            size parent = Root;
            bool changed = false;
        };
        std::vector<Node> m_nodes;

    public:
        static constexpr size Root = ~size{};
        size Update(std::span<const SceneObject> objects);
        const Matrix4x4& World(size index) const
        {
            return m_nodes.at(index).world;
        }
        size Parent(size index) const
        {
            return m_nodes.at(index).parent;
        }
        bool Changed(size index) const
        {
            return m_nodes.at(index).changed;
        }
    };
}
