#pragma once
#include "Domain/Scene/Transform.h"
#include <string>

namespace FlintEngine
{
    struct SceneObject
    {
        std::string m_id;
        std::string m_name;
        std::string m_component;
        Transform m_transform;
    };
}
