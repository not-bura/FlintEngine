#pragma once
#include "Domain/Collections/Span.hpp"
#include "Domain/Std/Containers.h"

#include "Application/Scene/SceneObjects.h"
#include "Application/Scene/WorldDocument.h"
#include "Domain/UTF8/UTF8Text.h"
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
            Rename,
            Components,
            Property
        };

        struct Edit
        {
            size object;
            Transform before, after;
            Operation operation;
            UTF8Text name;
            UTF8Text newName;
            FlintEngine::List<SceneObject> branch;
            size previous = 0;
        };

    private:
        Runtime::SceneObjects m_objects;
        FlintStd::shared_ptr<const Runtime::WorldDocument> m_world;
        FlintEngine::List<Edit> m_history;
        size m_cursor = 0;
        size m_nextId = 0;
        size m_selected = 0;
        bool m_active = true;
        // NOTE: Selection and history changes invalidate the serialized scene.
        mutable UTF8Text m_snapshot;
        UTF8Text Serialize() const;
        SceneSession(Runtime::SceneObjects objects, size selected, bool active);
        size BranchEnd() const;
        void Commit(Edit edit);
        void Apply(const Edit& edit, bool forward);

    public:
        SceneSession();
        static SceneSession Empty();
        SceneSession ForPlayback() const;
        const Runtime::WorldDocument* World() const
        {
            return m_world.get();
        }
        bool Active() const
        {
            return m_active;
        }
        const UTF8Text& CachedSnapshot() const&;
        const UTF8Text& CachedSnapshot() const&& = delete;
        UTF8Text Snapshot() const;
        static SceneSession Restore(const UTF8Text& data);
        const FlintEngine::List<SceneObject>& Objects() const
        {
            return m_objects.Read();
        }
        const Runtime::SceneObjects& Source() const
        {
            return m_objects;
        }
        const SceneObject& Selected() const;
        bool HasSelection() const
        {
            return m_active && !Objects().empty();
        }
        size Selection() const
        {
            return m_selected;
        }
        void Select(size index);
        bool Select(const EntityId& id);
        bool SetComponent(const UTF8Text& type, bool present, Span<const ComponentValue> defaults = {});
        bool SetValue(const ComponentValue& field);
        void Create(bool child = false);
        void Duplicate();
        void Remove();
        void Rename(const UTF8Text& name);
        void Change(const Transform& transform, Operation operation = Operation::Transform);
        Span<const Edit> History() const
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
