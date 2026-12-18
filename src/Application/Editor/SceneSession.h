#pragma once
#include "Domain/Scene/SceneObject.h"
#include "Domain/UTF8/UTF8Text.h"
#include <span>
#include <vector>

namespace FlintEngine::Editor
{
    class SceneSession
    {
    public:
        enum class Operation
        {
            Transform,
            ResetTransform,
            Create,
            Duplicate,
            Delete,
            Rename
        };

        struct Edit
        {
            size object;
            Transform before, after;
            Operation operation;
            UTF8Text name;
            UTF8Text newName;
            std::vector<SceneObject> branch;
            size previous = 0;
        };

    private:
        std::vector<SceneObject> m_objects;
        std::vector<Edit> m_history;
        size m_cursor = 0;
        size m_selected = 0;
        bool m_active = true;
        // NOTE: Selection and history changes invalidate the serialized scene.
        mutable UTF8Text m_snapshot;
        UTF8Text Serialize() const;
        SceneSession(const std::vector<SceneObject>& objects, size selected, bool active);
        size BranchEnd() const;
        void Commit(Edit edit);
        void Apply(const Edit& edit, bool forward);

    public:
        SceneSession();
        static SceneSession Empty();
        SceneSession ForPlayback() const;
        bool Active() const
        {
            return m_active;
        }
        const UTF8Text& CachedSnapshot() const&;
        const UTF8Text& CachedSnapshot() const&& = delete;
        UTF8Text Snapshot() const;
        static SceneSession Restore(const UTF8Text& data);
        const std::vector<SceneObject>& Objects() const;
        const SceneObject& Selected() const;
        bool HasSelection() const
        {
            return m_active && !m_objects.empty();
        }
        size Selection() const
        {
            return m_selected;
        }
        void Select(size index);
        void Create(bool child = false);
        void Duplicate();
        void Remove();
        void Rename(const UTF8Text& name);
        void Change(const Transform& transform, Operation operation = Operation::Transform);
        std::span<const Edit> History() const
        {
            return m_history;
        }
        size Cursor() const
        {
            return m_cursor;
        }
        void Seek(size cursor);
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
