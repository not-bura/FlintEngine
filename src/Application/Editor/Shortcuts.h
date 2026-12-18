#pragma once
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
        static constexpr std::array Layers{ Layer::Personal, Layer::Project, Layer::Editor, Layer::Default };

        using Keys = std::vector<UTF8Text>;

    private:
        struct Settings
        {
            Path path;
            std::map<UTF8Text, Keys> keys;
        };
        struct Preferences
        {
            std::set<std::pair<UTF8Text, UTF8Text>> muted;
            bool enabled = true;
            std::set<UTF8Text> exceptions;
        };
        std::array<Settings, 4> m_settings;
        using UserSettings = std::array<Preferences, 4>;
        UserSettings m_user{}, m_empty{};
        Path m_userPath;
        ProjectStorage& m_storage;
        Settings& At(Layer layer);
        const Settings& At(Layer layer) const;
        void Load(Layer layer, Path path);
        void Save(Layer layer) const;
        void SaveUser(const Path& path, const UserSettings& settings) const;
        void ReadUser(const Path& path);
        void CommitUser(UserSettings next);
        void Store(Layer layer, const UTF8Text& id, std::optional<Keys> keys);

    public:
        explicit Shortcuts(ProjectStorage& storage);
        void Initialize(Path personal, Path editor);
        void SetProject(const Path& file);
        bool Available(Layer layer) const;
        bool Enabled(Layer layer) const;
        bool Enabled(Layer layer, const UTF8Text& id) const;
        bool Ignored(Layer layer, const UTF8Text& id) const;
        const Keys* Get(Layer layer, const UTF8Text& id) const;
        std::optional<Layer> ActiveLayer(const UTF8Text& id) const;
        bool Muted(Layer layer, const UTF8Text& id, const UTF8Text& key) const;
        bool Conflict(Layer layer, const UTF8Text& id, const UTF8Text& key) const;
        Keys ActiveKeys(const UTF8Text& id) const;
        void Toggle(Layer layer);
        void Toggle(Layer layer, const UTF8Text& id);
        void ToggleKey(Layer layer, const UTF8Text& id, const UTF8Text& key);
        void EditKey(Layer layer, const UTF8Text& id, size index, std::optional<UTF8Text> key);
        void Assign(Layer layer, const UTF8Text& id, std::optional<UTF8Text> key);
    };
}
