#pragma once
#include "Domain/Scene/SceneObject.h"
#include <string>
#include <vector>

namespace FlintEngine::Editor
{
    class SceneSession
    {
        struct Edit
        {
            size m_object;
            Transform m_before, m_after;
        };

        std::vector<SceneObject> m_objects;
        std::vector<Edit> m_history;
        size m_cursor = 0;
        size m_selected = 0;

    public:
        SceneSession();
        const std::vector<SceneObject>& Objects() const;
        const SceneObject& Selected() const;
        void Select(size index);
        void Change(const Transform& transform);
        bool CanUndo() const
        {
            return m_cursor != 0;
        }
        bool CanRedo() const
        {
            return m_cursor < m_history.size();
        }
        void Undo();
        void Redo();
    };
}
