#pragma once
#include "Domain/Std/Text.h"

#include "Domain/Scene/Transform.h"
#include <string_view>

namespace FlintEngine::Editor
{
    struct VectorProperty
    {
        FlintStd::string_view key;
        FlintStd::string_view label;
        Vector3 Transform::* member;
        sf4 step;
    };

    inline constexpr VectorProperty TransformProperties[]{
        { "position", "Position", &Transform::position, 0.5f },
        { "rotation", "Rotation", &Transform::rotation, 5.f },
        { "scale", "Scale", &Transform::scale, 0.1f }
    };
    inline constexpr sf4 Vector3::* Axes[]{ &Vector3::X, &Vector3::Y, &Vector3::Z };
    inline constexpr FlintStd::string_view AxisNames = "XYZ";

    struct ScalarProperty
    {
        const VectorProperty* group = nullptr;
        sf4 Vector3::* axis = nullptr;
    };

    constexpr ScalarProperty FindTransformField(FlintStd::string_view key)
    {
        if (key.empty())
        {
            return {};
        }
        const auto _axis = AxisNames.find(key.back());
        key.remove_suffix(1);
        if (_axis != AxisNames.npos)
        {
            for (const auto& group : TransformProperties)
            {
                if (key == group.key)
                {
                    return { &group, Axes[_axis] };
                }
            }
        }
        return {};
    }
}
