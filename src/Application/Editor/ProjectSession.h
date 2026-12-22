#pragma once
#include "Domain/Std/Containers.h"

#include "SceneSession.h"
#include "Domain/IO/Path.h"

namespace FlintEngine::Editor
{
    class ProjectStorage
    {
    public:
        virtual ~ProjectStorage() = default;
        virtual UTF8Text Read(const Path& path) = 0;
        virtual bool Exists(const Path& path) = 0;
        virtual void Archive(const Path& path) = 0;
        virtual void Clear(const Path& path) = 0;
        virtual void Write(const Path& path, const UTF8Text& data, bool replace) = 0;
    };

    class ProjectSession
    {
    private:
        SceneSession& m_scene;
        ProjectStorage& m_storage;
        struct Tab
        {
            Path file;
            UTF8Text saved, checkpoint;
            SceneSession suspended = SceneSession::Empty();
        };
        Path m_folder;
        FlintEngine::List<Tab> m_tabs;
        size m_active = 0;
        void AddTab(Path path, SceneSession scene, UTF8Text saved);
        Path Recovery(const Path& path) const;

    public:
        ProjectSession(SceneSession& scene, ProjectStorage& storage, Path folder);
        void Open(const Path& path);
        void Select(size index);
        void Close();
        void Close(size index);
        size Count() const
        {
            return m_tabs.size();
        }
        size ActiveTab() const
        {
            return m_active;
        }
        const Path& File(size index) const
        {
            return m_tabs.at(index).file;
        }
        bool Dirty(size index) const;
        void Save(const Path& path, bool create = false);
        void Checkpoint();
        bool Dirty() const;
        const Path& File() const
        {
            return File(m_active);
        }
    };
}
