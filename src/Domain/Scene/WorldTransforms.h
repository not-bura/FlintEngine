#pragma once
#include "Domain/Collections/Span.hpp"
#include "Domain/Std/Containers.h"

#include "Domain/Math/Matrix4x4.h"
#include "Domain/Scene/SceneObject.h"

namespace FlintEngine::Runtime
{
    class WorldTransforms
    {
    private:
        struct Node
        {
            Transform local;
            Matrix4x4 world;
            size parent = ROOT;
            bool changed = false;
        };
        FlintEngine::List<Node> m_nodes;

    public:
        static constexpr size ROOT = ~size(0);
        size Update(Span<const SceneObject> objects);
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
