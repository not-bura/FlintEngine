#pragma once
#include "SceneSession.h"
#include "Domain/IO/Path.h"

namespace FlintEngine::Editor
{
    class ProjectStorage
    {
    public:
        virtual ~ProjectStorage() = default;
        virtual Utf8Text Read(const Path& path) = 0;
        virtual bool Exists(const Path& path) = 0;
        virtual void Archive(const Path& path) = 0;
        virtual void Clear(const Path& path) = 0;
        virtual void Write(const Path& path, const Utf8Text& data, bool replace) = 0;
    };

    class ProjectSession
    {
        SceneSession& m_scene;
        ProjectStorage& m_storage;
        Path m_folder, m_path;
        Utf8Text m_saved, m_checkpoint;
        Path Recovery(const Path& path) const;
        void Apply(Path path, SceneSession scene, Utf8Text saved);

    public:
        ProjectSession(SceneSession& scene, ProjectStorage& storage, Path folder);
        void Open(const Path& path);
        void Save(const Path& path, bool create = false);
        void Checkpoint();
        bool Dirty() const;
        const Path& File() const
        {
            return m_path;
        }
    };
}
