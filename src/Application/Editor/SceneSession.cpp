#include "SceneSession.h"
#include <stdexcept>

namespace FlintEngine::Editor
{
    SceneSession::SceneSession()
        : m_objects{ { "camera", "Main Camera", "Camera", { { 0, 1, -10 } } },
                     { "light", "Directional Light", "Light", { { 0, 3, 0 }, { 50, -30, 0 } } },
                     { "cube", "Cube", "Mesh Renderer", {} } }
    {
    }

    const std::vector<SceneObject>& SceneSession::Objects() const
    {
        return m_objects;
    }

    const SceneObject& SceneSession::Selected() const
    {
        return m_objects[m_selected];
    }

    void SceneSession::Select(size index)
    {
        if (index >= m_objects.size())
        {
            throw std::out_of_range("Unknown object");
        }
        m_selected = index;
    }

    void SceneSession::Change(const Transform& transform)
    {
        m_history.resize(m_cursor);
        m_history.push_back({ m_selected, Selected().m_transform, transform });
        ++m_cursor;
        m_objects[m_selected].m_transform = transform;
    }

    void SceneSession::Undo()
    {
        if (m_cursor)
        {
            const auto& _edit = m_history[--m_cursor];
            m_selected = _edit.m_object;
            m_objects[m_selected].m_transform = _edit.m_before;
        }
    }

    void SceneSession::Redo()
    {
        if (m_cursor < m_history.size())
        {
            const auto& _edit = m_history[m_cursor++];
            m_selected = _edit.m_object;
            m_objects[m_selected].m_transform = _edit.m_after;
        }
    }
}
