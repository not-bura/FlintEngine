#pragma once
#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Values.h"

#include "ProjectSession.h"
#include <array>
#include <map>
#include <optional>
#include <set>

namespace FlintEngine::Editor
{
    class Shortcuts
    {
    public:
        enum class Layer : ui4
        {
            Personal,
            Project,
            Editor,
            Default
        };
        static constexpr FlintEngine::Array Layers{ Layer::Personal, Layer::Project, Layer::Editor, Layer::Default };

        using Keys = FlintEngine::List<UTF8Text>;

    private:
        struct Settings
        {
            Path path;
            FlintStd::map<UTF8Text, Keys> keys;
        };
        struct Preferences
        {
            FlintStd::set<FlintStd::pair<UTF8Text, UTF8Text>> muted;
            bool enabled = true;
            FlintStd::set<UTF8Text> exceptions;
        };
        FlintEngine::Array<Settings, 4> m_settings;
        using UserSettings = FlintEngine::Array<Preferences, 4>;
        UserSettings m_user{};
        Path m_userPath;
        ProjectStorage& m_storage;
        Settings& At(Layer layer);
        const Settings& At(Layer layer) const;
        void Load(Layer layer, Path path);
        void Save(Layer layer) const;
        void SaveUser(const Path& path, const UserSettings& settings) const;
        void ReadUser(const Path& path);
        void CommitUser(UserSettings next);
        void Store(Layer layer, const UTF8Text& id, FlintStd::optional<Keys> keys);

    public:
        explicit Shortcuts(ProjectStorage& storage);
        void Initialize(Path personal, Path editor);
        void SetProject(const Path& file);
        bool Available(Layer layer) const;
        bool Enabled(Layer layer) const;
        bool Enabled(Layer layer, const UTF8Text& id) const;
        bool Ignored(Layer layer, const UTF8Text& id) const;
        const Keys* Get(Layer layer, const UTF8Text& id) const;
        FlintStd::optional<Layer> ActiveLayer(const UTF8Text& id) const;
        bool Muted(Layer layer, const UTF8Text& id, const UTF8Text& key) const;
        bool Conflict(Layer layer, const UTF8Text& id, const UTF8Text& key) const;
        Keys ActiveKeys(const UTF8Text& id) const;
        void Toggle(Layer layer);
        void Toggle(Layer layer, const UTF8Text& id);
        void ToggleKey(Layer layer, const UTF8Text& id, const UTF8Text& key);
        void EditKey(Layer layer, const UTF8Text& id, size index, FlintStd::optional<UTF8Text> key);
        void Assign(Layer layer, const UTF8Text& id, FlintStd::optional<UTF8Text> key);
    };
}
