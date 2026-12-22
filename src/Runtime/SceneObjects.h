#pragma once
#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Memory.h"

#include "Domain/Scene/SceneObject.h"
#include <memory>
#include <vector>

namespace FlintEngine::Runtime
{
    // NOTE: Views retain this owner, not the backing vector, across project switches and edits.
    class SceneObjects
    {
    private:
        FlintStd::shared_ptr<FlintEngine::List<SceneObject>> m_data;

    public:
        explicit SceneObjects(FlintEngine::List<SceneObject> data)
            : m_data(FlintStd::make_shared<FlintEngine::List<SceneObject>>(FlintStd::move(data)))
        {
        }

        const FlintEngine::List<SceneObject>& Read() const& noexcept
        {
            return *m_data;
        }

        FlintEngine::List<SceneObject>& Write() &
        {
            if (m_data.use_count() > 1)
            {
                m_data = FlintStd::make_shared<FlintEngine::List<SceneObject>>(*m_data);
            }
            return *m_data;
        }
    };
}
