#pragma once
#include "Domain/Scene/SceneObject.h"
#include <memory>
#include <vector>

namespace FlintEngine::Runtime
{
    // NOTE: Views retain this owner, not the backing vector, across project switches and edits.
    class SceneObjects
    {
    private:
        std::shared_ptr<std::vector<SceneObject>> m_data;

    public:
        explicit SceneObjects(std::vector<SceneObject> data)
            : m_data(std::make_shared<std::vector<SceneObject>>(std::move(data)))
        {
        }

        const std::vector<SceneObject>& Read() const& noexcept
        {
            return *m_data;
        }

        std::vector<SceneObject>& Write() &
        {
            if (m_data.use_count() > 1)
            {
                m_data = std::make_shared<std::vector<SceneObject>>(*m_data);
            }
            return *m_data;
        }
    };
}
