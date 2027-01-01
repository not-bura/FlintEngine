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
        FlintStd::shared_ptr<FlintEngine::List<SceneObject>> m_buffer;

    public:
        explicit SceneObjects(FlintEngine::List<SceneObject> buffer)
            : m_buffer(FlintStd::make_shared<FlintEngine::List<SceneObject>>(FlintStd::move(buffer)))
        {
        }

        const FlintEngine::List<SceneObject>& Read() const& noexcept
        {
            return *m_buffer;
        }

        FlintEngine::List<SceneObject>& Write() &
        {
            if (m_buffer.use_count() > 1)
            {
                m_buffer = FlintStd::make_shared<FlintEngine::List<SceneObject>>(*m_buffer);
            }
            return *m_buffer;
        }
    };
}
