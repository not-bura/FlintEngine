#include "Domain/Std/Containers.h"
#include "Domain/Collections/Span.hpp"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Math.h"

#include "WorldTransforms.h"
#include <array>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace FlintEngine::Runtime
{
    namespace
    {
        bool Equal(const Vector3& a, const Vector3& b)
        {
            return a.X == b.X && a.Y == b.Y && a.Z == b.Z;
        }

        Matrix4x4 LocalMatrix(const Transform& transform)
        {
            constexpr sf4 RAD = FlintStd::numbers::pi_v<sf4> / 180;
            const auto& _r = transform.rotation;
            const auto& _s = transform.scale;
            const auto& _p = transform.position;
            auto _matrix = Matrix4x4::RotationX(_r.X * RAD)
                               .MultiplyAffine(Matrix4x4::RotationY(_r.Y * RAD))
                               .MultiplyAffine(Matrix4x4::RotationZ(_r.Z * RAD))
                               .MultiplyAffine(Matrix4x4::Scale(_s.X, _s.Y, _s.Z));
            _matrix.SetTranslation(_p.X, _p.Y, _p.Z);
            return _matrix;
        }
    }

    size WorldTransforms::Update(Span<const SceneObject> objects)
    {
        FlintEngine::Array<size, 65> _ancestors{};
        const auto _previous = m_nodes.size();
        m_nodes.resize(objects.size());
        size _updated = 0;
        ui4 _limit = 0;
        for (size i = 0; i < objects.size(); ++i)
        {
            const auto _depth = objects[i].depth;
            if (_depth > _limit || _depth >= _ancestors.size())
            {
                m_nodes.clear();
                throw FlintStd::runtime_error("Invalid scene hierarchy");
            }
            _limit = _depth + 1;
            const auto _parent = _depth ? _ancestors[_depth - 1] : ROOT;
            _ancestors[_depth] = i;

            const auto& _local = objects[i].transform;
            auto& _node = m_nodes[i];
            _node.changed = i >= _previous || _node.parent != _parent ||
                            (_parent != ROOT && m_nodes[_parent].changed) ||
                            !Equal(_local.position, _node.local.position) ||
                            !Equal(_local.rotation, _node.local.rotation) || !Equal(_local.scale, _node.local.scale);
            if (!_node.changed)
            {
                continue;
            }

            const auto _matrix = LocalMatrix(_local);
            _node.world = _parent == ROOT ? _matrix : m_nodes[_parent].world.MultiplyAffine(_matrix);
            for (const auto value : _node.world.values)
            {
                if (!FlintStd::isfinite(value))
                {
                    m_nodes.clear();
                    throw FlintStd::runtime_error("World transform overflow");
                }
            }
            _node.local = _local;
            _node.parent = _parent;
            ++_updated;
        }
        return _updated;
    }
}
