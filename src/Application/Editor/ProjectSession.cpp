#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Text.h"

#include "ProjectSession.h"
#include <stdexcept>

namespace FlintEngine::Editor
{
    ProjectSession::ProjectSession(SceneSession& scene, ProjectStorage& storage, Path folder)
        : m_scene(scene)
        , m_storage(storage)
        , m_folder(FlintStd::move(folder))
    {
        Open({});
    }

    Path ProjectSession::Recovery(const Path& path) const
    {
        if (path.Empty())
        {
            return m_folder.Join(UTF8Text("Empty.draft"));
        }
        // NOTE: Projects bundled with the editor keep their draft key when the folder moves.
        const auto _key = path.RelativeIfInside(m_folder.Parent()).GenericUTF8();
        ui8 _hash = 14695981039346656037ull;
        for (::size i = 0; i < _key.View().ByteLength(); ++i)
        {
            _hash = (_hash ^ _key.View().ByteAt(i)) * 1099511628211ull;
        }
        return m_folder.Join(UTF8Text(FlintStd::to_string(_hash) + ".draft"));
    }

    void ProjectSession::AddTab(Path path, SceneSession scene, UTF8Text saved)
    {
        const bool _replace = !m_tabs.empty() && File().Empty() && !m_scene.Active() && !Dirty();
        Tab _tab{ FlintStd::move(path), FlintStd::move(saved), scene.Snapshot() };
        if (_replace)
        {
            m_tabs[m_active] = FlintStd::move(_tab);
        }
        else
        {
            m_tabs.push_back(FlintStd::move(_tab));
            if (m_tabs.size() > 1)
            {
                m_tabs[m_active].suspended = FlintStd::move(m_scene);
            }
            m_active = m_tabs.size() - 1;
        }
        m_scene = FlintStd::move(scene);
    }

    void ProjectSession::Select(size index)
    {
        if (index == m_active)
        {
            return;
        }
        auto& _next = m_tabs.at(index);
        Checkpoint();
        m_tabs[m_active].suspended = FlintStd::move(m_scene);
        m_scene = FlintStd::move(_next.suspended);
        m_active = index;
    }

    void ProjectSession::Close()
    {
        Close(m_active);
    }

    void ProjectSession::Close(size index)
    {
        if (index >= Count())
        {
            return;
        }
        if (Count() == 1)
        {
            if (File().Empty())
            {
                return;
            }
            Open({});
        }
        else if (index == m_active)
        {
            Select(index ? index - 1 : 1);
        }
        m_tabs.erase(m_tabs.begin() + index);
        if (m_active > index)
        {
            --m_active;
        }
    }

    void ProjectSession::Open(const Path& path)
    {
        for (size i = 0; i < Count(); ++i)
        {
            if (File(i) == path)
            {
                Select(i);
                return;
            }
        }
        if (Count())
        {
            Checkpoint();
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
                    _scene = SceneSession::Restore(UTF8Text(FlintStd::string(_data.View().substr(_saved.View().size()))));
                    _valid = true;
                }
            }
            catch (const FlintStd::runtime_error&)
            {
                // NOTE: Preserve malformed drafts for manual recovery.
            }
            if (!_valid)
            {
                m_storage.Archive(_draft);
            }
        }
        AddTab(path, FlintStd::move(_scene), FlintStd::move(_saved));
    }

    void ProjectSession::Save(const Path& path, bool create)
    {
        if (path.Empty())
        {
            throw FlintStd::runtime_error("Choose a project file first");
        }
        for (size i = 0; i < Count(); ++i)
        {
            if (File(i) == path && (create || i != m_active))
            {
                throw FlintStd::runtime_error("That project is already open.");
            }
        }
        if (create)
        {
            Checkpoint();
        }
        else if (path == File() && SceneSession::Restore(m_storage.Read(path)).Snapshot() != m_tabs[m_active].saved)
        {
            throw FlintStd::runtime_error("Project changed on disk. Use Save As to keep both versions.");
        }
        auto _newScene = create ? SceneSession{} : SceneSession::Empty();
        const auto _data = create ? _newScene.Snapshot() : m_scene.Snapshot();
        m_storage.Write(path, _data, !create);
        const bool _promote = !create && File().Empty();
        if (create)
        {
            AddTab(path, FlintStd::move(_newScene), _data);
        }
        else
        {
            auto& _tab = m_tabs[m_active];
            _tab.file = path;
            _tab.saved = _data;
            _tab.checkpoint = _data;
        }
        m_storage.Clear(Recovery(path));
        if (_promote)
        {
            m_storage.Clear(Recovery({}));
        }
    }

    void ProjectSession::Checkpoint()
    {
        auto _data = m_scene.Snapshot();
        auto& _tab = m_tabs[m_active];
        if (_data == _tab.checkpoint)
        {
            return;
        }
        m_storage.Write(Recovery(_tab.file), _tab.saved + _data, true);
        _tab.checkpoint = FlintStd::move(_data);
    }

    bool ProjectSession::Dirty() const
    {
        return Dirty(m_active);
    }

    bool ProjectSession::Dirty(size index) const
    {
        const auto& _tab = m_tabs.at(index);
        return index == m_active ? m_scene.CachedSnapshot() != _tab.saved : _tab.checkpoint != _tab.saved;
    }
}
