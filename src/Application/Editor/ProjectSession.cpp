#include "ProjectSession.h"
#include <stdexcept>

namespace FlintEngine::Editor
{
    ProjectSession::ProjectSession(SceneSession& scene, ProjectStorage& storage, Path folder)
        : m_scene(scene)
        , m_storage(storage)
        , m_folder(std::move(folder))
    {
        Open({});
    }

    Path ProjectSession::Recovery(const Path& path) const
    {
        if (path.Empty())
        {
            return m_folder.Join(Utf8Text("Empty.draft"));
        }
        // NOTE: Projects bundled with the editor keep their draft key when the folder moves.
        const auto _key = path.RelativeIfInside(m_folder.Parent()).GenericUtf8();
        ui8 _hash = 14695981039346656037ull;
        for (ui1 byte : _key.View())
        {
            _hash = (_hash ^ byte) * 1099511628211ull;
        }
        return m_folder.Join(Utf8Text(std::to_string(_hash) + ".draft"));
    }

    void ProjectSession::Apply(Path path, SceneSession scene, Utf8Text saved)
    {
        m_checkpoint = scene.Snapshot();
        m_scene = std::move(scene);
        m_path = std::move(path);
        m_saved = std::move(saved);
    }

    void ProjectSession::Open(const Path& path)
    {
        if (!m_checkpoint.Empty())
        {
            Checkpoint();
            if (path == m_path)
            {
                return;
            }
        }
        auto _scene = path.Empty() ? SceneSession::Empty() : SceneSession::Restore(m_storage.Read(path));
        auto _saved = _scene.Snapshot();
        const auto _draft = Recovery(path);
        if (m_storage.Exists(_draft))
        {
            bool _valid = false;
            try
            {
                const auto _data = m_storage.Read(_draft);
                if (_data.View().starts_with(_saved.View()))
                {
                    _scene = SceneSession::Restore(Utf8Text(std::string(_data.View().substr(_saved.View().size()))));
                    _valid = true;
                }
            }
            catch (const std::runtime_error&)
            {
                // NOTE: Preserve malformed drafts for manual recovery.
            }
            if (!_valid)
            {
                m_storage.Archive(_draft);
            }
        }
        Apply(path, std::move(_scene), std::move(_saved));
    }

    void ProjectSession::Save(const Path& path, bool create)
    {
        if (path.Empty())
        {
            throw std::runtime_error("Choose a project file first");
        }
        if (create)
        {
            Checkpoint();
        }
        else if (path == m_path && SceneSession::Restore(m_storage.Read(path)).Snapshot() != m_saved)
        {
            throw std::runtime_error("Project changed on disk. Use Save As to keep both versions.");
        }
        auto _scene = create ? SceneSession{} : m_scene;
        const auto _data = _scene.Snapshot();
        m_storage.Write(path, _data, !create);
        const bool _promote = !create && m_path.Empty();
        Apply(path, std::move(_scene), _data);
        m_storage.Clear(Recovery(path));
        if (_promote)
        {
            m_storage.Clear(Recovery({}));
        }
    }

    void ProjectSession::Checkpoint()
    {
        auto _data = m_scene.Snapshot();
        if (_data == m_checkpoint)
        {
            return;
        }
        m_storage.Write(Recovery(m_path), m_saved + _data, true);
        m_checkpoint = std::move(_data);
    }

    bool ProjectSession::Dirty() const
    {
        return m_scene.Snapshot() != m_saved;
    }
}
