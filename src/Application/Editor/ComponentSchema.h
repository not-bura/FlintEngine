#pragma once
#include "Domain/Std/Text.h"

#include "Domain/Scene/Transform.h"
#include <string_view>

namespace FlintEngine::Editor
{
    struct VectorProperty
    {
        UTF8StringView key;
        UTF8StringView label;
        Vector3 Transform::* member;
        sf4 step;
    };

    inline constexpr VectorProperty TRANSFORM_PROPERTIES[]{
        { "position", "Position", &Transform::position, 0.5f },
        { "rotation", "Rotation", &Transform::rotation, 5.f },
        { "scale", "Scale", &Transform::scale, 0.1f }
    };
    inline constexpr sf4 Vector3::* AXES[]{ &Vector3::X, &Vector3::Y, &Vector3::Z };
    inline constexpr UTF8StringView AXIS_NAMES = "XYZ";

    struct ScalarProperty
    {
        const VectorProperty* group = nullptr;
        sf4 Vector3::* axis = nullptr;
    };

    constexpr ScalarProperty FindTransformField(UTF8StringView key)
    {
        if (key.empty())
        {
            return {};
        }
        const auto _axis = AXIS_NAMES.find(key.back());
        key.remove_suffix(1);
        if (_axis != AXIS_NAMES.NPOS)
        {
            for (const auto& group : TRANSFORM_PROPERTIES)
            {
                if (key == group.key)
                {
                    return { &group, AXES[_axis] };
                }
            }
        }
        return {};
    }
}
