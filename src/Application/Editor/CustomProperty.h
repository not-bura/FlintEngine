#pragma once
#include "Domain/Scene/SceneObject.h"
#include <cmath>

namespace FlintEngine::Editor
{
    struct CustomProperty
    {
        ComponentValue initial;
        UTF8Text kind;
        UTF8Text label;
        sf4 minimum;
        sf4 maximum;

        bool Accepts(double value) const
        {
            return value >= minimum && value <= maximum && (kind == "float" || std::trunc(value) == value);
        }

        sf4 Read(const SceneObject& object) const
        {
            return object.Value(initial.type, initial.key, initial.value);
        }
    };
}
