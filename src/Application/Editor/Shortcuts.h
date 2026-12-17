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

        using Keys = std::vector<Utf8Text>;

    private:
        struct Settings
        {
            Path path;
            std::map<Utf8Text, Keys> keys;
        };
        struct Preferences
        {
            std::set<std::pair<Utf8Text, Utf8Text>> muted;
            bool enabled = true;
            std::set<Utf8Text> exceptions;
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
        void Store(Layer layer, const Utf8Text& id, std::optional<Keys> keys);

    public:
        explicit Shortcuts(ProjectStorage& storage);
        void Initialize(Path personal, Path editor);
        void SetProject(const Path& file);
        bool Available(Layer layer) const;
        bool Enabled(Layer layer) const;
        bool Enabled(Layer layer, const Utf8Text& id) const;
        bool Ignored(Layer layer, const Utf8Text& id) const;
        const Keys* Get(Layer layer, const Utf8Text& id) const;
        std::optional<Layer> ActiveLayer(const Utf8Text& id) const;
        bool Muted(Layer layer, const Utf8Text& id, const Utf8Text& key) const;
        bool Conflict(Layer layer, const Utf8Text& id, const Utf8Text& key) const;
        Keys ActiveKeys(const Utf8Text& id) const;
        void Toggle(Layer layer);
        void Toggle(Layer layer, const Utf8Text& id);
        void ToggleKey(Layer layer, const Utf8Text& id, const Utf8Text& key);
        void EditKey(Layer layer, const Utf8Text& id, size index, std::optional<Utf8Text> key);
        void Assign(Layer layer, const Utf8Text& id, std::optional<Utf8Text> key);
    };
}
