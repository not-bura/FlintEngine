#include "Shortcuts.h"
#include <algorithm>
#include <sstream>
#include <stdexcept>

namespace FlintEngine::Editor
{
    Shortcuts::Shortcuts(ProjectStorage& storage)
        : m_storage(storage)
    {
        auto& _keys = At(Layer::Default).keys;
        _keys[Utf8Text("new-project")].emplace_back("Ctrl+N");
        _keys[Utf8Text("open-project")].emplace_back("Ctrl+O");
        _keys[Utf8Text("save-project")].emplace_back("Ctrl+S");
        _keys[Utf8Text("save-as")].emplace_back("Ctrl+Shift+S");
        _keys[Utf8Text("reload")].emplace_back("F5");
        _keys[Utf8Text("undo")].emplace_back("Ctrl+Z");
        _keys[Utf8Text("redo")].emplace_back("Ctrl+Y");
        _keys[Utf8Text("undo")].emplace_back("MouseBack");
        _keys[Utf8Text("redo")].emplace_back("MouseForward");
    }

    Shortcuts::Settings& Shortcuts::At(Layer layer)
    {
        return m_settings.at(static_cast<ui4>(layer));
    }

    const Shortcuts::Settings& Shortcuts::At(Layer layer) const
    {
        return m_settings.at(static_cast<ui4>(layer));
    }

    void Shortcuts::Initialize(Path personal, Path editor)
    {
        Load(Layer::Editor, std::move(editor));
        Load(Layer::Personal, std::move(personal));
        SetProject({});
    }

    void Shortcuts::SetProject(const Path& file)
    {
        At(Layer::Project) = {};
        m_user = {};
        m_userPath = {};
        const auto& _personal = At(Layer::Personal).path;
        if (file.Empty())
        {
            m_user = m_empty;
            if (!_personal.Empty())
            {
                ReadUser(Path::FromUtf8(_personal.ToUtf8() + Utf8Text(".state")));
            }
            return;
        }
        Load(Layer::Project, Path::FromUtf8(file.ToUtf8() + Utf8Text(".shortcuts")));
        if (!_personal.Empty())
        {
            const auto _folder = Path::FromUtf8(file.ToUtf8() + Utf8Text(".user"));
            const auto _sid = _personal.Parent().Stem();
            ReadUser(_folder.Join(_sid.Empty() ? _personal.Stem() : _sid).Join(Utf8Text("Shortcuts.cfg")));
        }
    }

    namespace
    {
        template <typename T> void ReadFlag(std::istream& input, const std::string& tag, T& settings)
        {
            ui4 _index{};
            std::string _id, _key;
            if (!(input >> _index) || _index >= settings.size())
            {
                throw std::runtime_error("Invalid shortcut layer");
            }
            auto& _entry = settings[_index];
            if (tag == "off")
            {
                _entry.enabled = false;
            }
            else if (tag == "mute" && (input >> _id >> _key))
            {
                _entry.muted.emplace(Utf8Text(_id), Utf8Text(_key));
            }
            else if ((tag == "ignore" || tag == "except") && (input >> _id))
            {
                _entry.exceptions.emplace(_id);
            }
            else
            {
                throw std::runtime_error("Unknown shortcut preference");
            }
        }
    }

    void Shortcuts::ReadUser(const Path& path)
    {
        if (m_storage.Exists(path))
        {
            const auto _data = m_storage.Read(path);
            std::istringstream _in{ std::string(_data.View()) };
            std::string _tag;
            if (!(_in >> _tag) || _tag != "FlintShortcutUser1")
            {
                throw std::runtime_error("Invalid user shortcut preferences");
            }
            UserSettings _next{};
            while (_in >> _tag)
            {
                ReadFlag(_in, _tag, _next);
            }
            m_user = std::move(_next);
        }
        m_userPath = path;
    }

    void Shortcuts::Load(Layer layer, Path path)
    {
        Settings _next;
        _next.path = std::move(path);
        if (m_storage.Exists(_next.path))
        {
            const auto _data = m_storage.Read(_next.path);
            std::istringstream _in{ std::string(_data.View()) };
            std::string _tag, _id, _key;
            if (!(_in >> _tag) || (_tag != "FlintShortcuts1" && _tag != "FlintShortcuts2" && _tag != "FlintShortcuts3"))
            {
                throw std::runtime_error("Invalid shortcut file");
            }
            const bool _legacy = _tag != "FlintShortcuts3";
            UserSettings _old{};
            while (_in >> _tag)
            {
                if (_tag == "base" && (_in >> _id))
                {
                    const Utf8Text _command(_id);
                    if (const auto* _base = Get(Layer::Default, _command))
                    {
                        _next.keys.emplace(_command, *_base);
                    }
                    continue;
                }
                if (_tag == "bind" || _tag == "add" || _tag == "drop")
                {
                    if (!(_in >> _id >> _key))
                    {
                        throw std::runtime_error("Invalid shortcut assignment");
                    }
                    const Utf8Text _command(_id);
                    auto [_entry, _inserted] = _next.keys.try_emplace(_command);
                    auto& _list = _entry->second;
                    if (_inserted && _tag != "bind")
                    {
                        if (const auto* _base = Get(Layer::Default, _command))
                        {
                            _list = *_base;
                        }
                    }
                    const Utf8Text _binding(_key);
                    if (_tag == "drop")
                    {
                        std::erase(_list, _binding);
                    }
                    else if (_key != "-" && std::ranges::find(_list, _binding) == _list.end())
                    {
                        _list.push_back(_binding);
                    }
                }
                else if (_legacy && layer == Layer::Personal)
                {
                    ReadFlag(_in, _tag, _old);
                }
                else
                {
                    throw std::runtime_error("Invalid shortcut setting");
                }
            }
            if (_legacy && layer == Layer::Personal)
            {
                for (auto& preference : _old)
                {
                    if (!preference.enabled)
                    {
                        preference.exceptions.clear();
                    }
                }
                m_empty = std::move(_old);
            }
        }
        At(layer) = std::move(_next);
    }

    void Shortcuts::Save(Layer layer) const
    {
        const auto& _settings = At(layer);
        if (layer == Layer::Personal)
        {
            // NOTE: Keep legacy preferences when the combined file is rewritten as bindings only.
            const auto _state = Path::FromUtf8(_settings.path.ToUtf8() + Utf8Text(".state"));
            if (!m_storage.Exists(_state) &&
                std::ranges::any_of(
                    m_empty, [](const Preferences& entry)
                    { return !entry.enabled || !entry.exceptions.empty() || !entry.muted.empty(); }))
            {
                SaveUser(_state, m_empty);
            }
        }
        std::ostringstream _out;
        _out << "FlintShortcuts3\n";
        for (const auto& [id, keys] : _settings.keys)
        {
            if (keys.empty())
            {
                _out << "bind " << id.View() << " -\n";
                continue;
            }
            // NOTE: Use the stable built-in list as a base, never a different project's overrides.
            const auto* _base = Get(Layer::Default, id);
            if (_base && keys == *_base)
            {
                _out << "base " << id.View() << '\n';
                continue;
            }
            Keys _retained;
            if (_base)
            {
                for (const auto& key : *_base)
                {
                    if (std::ranges::find(keys, key) != keys.end())
                    {
                        _retained.push_back(key);
                    }
                }
            }
            const bool _delta = !_retained.empty() && std::equal(_retained.begin(), _retained.end(), keys.begin());
            if (_delta)
            {
                for (const auto& key : *_base)
                {
                    if (std::ranges::find(keys, key) == keys.end())
                    {
                        _out << "drop " << id.View() << ' ' << key.View() << '\n';
                    }
                }
            }
            for (size i = _delta ? _retained.size() : 0; i < keys.size(); ++i)
            {
                _out << (_delta ? "add " : "bind ") << id.View() << ' ' << keys[i].View() << '\n';
            }
        }
        m_storage.Write(_settings.path, Utf8Text(_out.str()), true);
    }

    void Shortcuts::SaveUser(const Path& path, const UserSettings& settings) const
    {
        if (path.Empty())
        {
            throw std::runtime_error("User preferences unavailable");
        }
        std::ostringstream _out;
        _out << "FlintShortcutUser1\n";
        for (ui4 i = 0; i < settings.size(); ++i)
        {
            const auto& _flags = settings[i];
            if (!_flags.enabled)
            {
                _out << "off " << i << '\n';
            }
            for (const auto& id : _flags.exceptions)
            {
                _out << "except " << i << ' ' << id.View() << '\n';
            }
            for (const auto& [id, key] : _flags.muted)
            {
                _out << "mute " << i << ' ' << id.View() << ' ' << key.View() << '\n';
            }
        }
        m_storage.Write(path, Utf8Text(_out.str()), true);
    }

    void Shortcuts::CommitUser(UserSettings next)
    {
        SaveUser(m_userPath, next);
        m_user = std::move(next);
    }

    bool Shortcuts::Available(Layer layer) const
    {
        return layer == Layer::Default || !At(layer).path.Empty();
    }

    bool Shortcuts::Enabled(Layer layer) const
    {
        return Available(layer) && m_user.at(static_cast<ui4>(layer)).enabled;
    }

    bool Shortcuts::Ignored(Layer layer, const Utf8Text& id) const
    {
        return !Enabled(layer, id);
    }

    bool Shortcuts::Enabled(Layer layer, const Utf8Text& id) const
    {
        const auto& _flags = m_user.at(static_cast<ui4>(layer));
        return Available(layer) && (_flags.enabled != _flags.exceptions.contains(id));
    }

    const Shortcuts::Keys* Shortcuts::Get(Layer layer, const Utf8Text& id) const
    {
        const auto& _keys = At(layer).keys;
        const auto _found = _keys.find(id);
        return _found == _keys.end() ? nullptr : &_found->second;
    }

    std::optional<Shortcuts::Layer> Shortcuts::ActiveLayer(const Utf8Text& id) const
    {
        for (auto layer : Layers)
        {
            if (Enabled(layer, id) && Get(layer, id))
            {
                return layer;
            }
        }
        return {};
    }

    bool Shortcuts::Muted(Layer layer, const Utf8Text& id, const Utf8Text& key) const
    {
        return m_user.at(static_cast<ui4>(layer)).muted.contains({ id, key });
    }

    bool Shortcuts::Conflict(Layer layer, const Utf8Text& id, const Utf8Text& key) const
    {
        for (auto scope : Layers)
        {
            if (scope > layer)
            {
                break;
            }
            for (const auto& [other, keys] : At(scope).keys)
            {
                if (other != id && std::ranges::find(keys, key) != keys.end() && ActiveLayer(other) == scope &&
                    !Muted(scope, other, key))
                {
                    return true;
                }
            }
        }
        return false;
    }

    Shortcuts::Keys Shortcuts::ActiveKeys(const Utf8Text& id) const
    {
        Keys _result;
        if (const auto _layer = ActiveLayer(id))
        {
            for (const auto& key : *Get(*_layer, id))
            {
                if (!Muted(*_layer, id, key) && !Conflict(*_layer, id, key))
                {
                    _result.push_back(key);
                }
            }
        }
        return _result;
    }

    void Shortcuts::Toggle(Layer layer)
    {
        auto _next = m_user;
        auto& _flags = _next.at(static_cast<ui4>(layer));
        _flags.enabled = !_flags.enabled;
        _flags.exceptions.clear();
        CommitUser(std::move(_next));
    }

    void Shortcuts::Toggle(Layer layer, const Utf8Text& id)
    {
        auto _next = m_user;
        auto& _exceptions = _next.at(static_cast<ui4>(layer)).exceptions;
        if (!_exceptions.erase(id))
        {
            _exceptions.insert(id);
        }
        CommitUser(std::move(_next));
    }

    void Shortcuts::ToggleKey(Layer layer, const Utf8Text& id, const Utf8Text& key)
    {
        auto _next = m_user;
        auto& _muted = _next.at(static_cast<ui4>(layer)).muted;
        if (!_muted.erase({ id, key }))
        {
            _muted.emplace(id, key);
        }
        CommitUser(std::move(_next));
    }

    void Shortcuts::Assign(Layer layer, const Utf8Text& id, std::optional<Utf8Text> key)
    {
        if (!key)
        {
            Store(layer, id, std::nullopt);
            return;
        }
        Store(layer, id, key->Empty() ? Keys{} : Keys{ *key });
    }

    void Shortcuts::EditKey(Layer layer, const Utf8Text& id, size index, std::optional<Utf8Text> key)
    {
        const auto* _old = Get(layer, id);
        auto _list = _old ? *_old : Keys{};
        if (index > _list.size())
        {
            throw std::out_of_range("Invalid shortcut index");
        }
        if (!key)
        {
            if (index < _list.size())
            {
                _list.erase(_list.begin() + index);
            }
        }
        else
        {
            const auto _match = std::ranges::find(_list, *key);
            if (key->Empty() || (_match != _list.end() && _match != _list.begin() + index))
            {
                throw std::runtime_error("Key already registered");
            }
            if (index == _list.size())
            {
                _list.push_back(*key);
            }
            else
            {
                _list[index] = *key;
            }
        }
        Store(layer, id, _list.empty() ? std::nullopt : std::optional{ std::move(_list) });
    }

    void Shortcuts::Store(Layer layer, const Utf8Text& id, std::optional<Keys> key)
    {
        if (layer == Layer::Default || !Available(layer))
        {
            throw std::runtime_error("Read-only shortcut layer");
        }
        auto& _keys = At(layer).keys;
        if (key)
        {
            for (const auto& [other, bindings] : _keys)
            {
                for (const auto& binding : bindings)
                {
                    if (other != id && std::ranges::find(*key, binding) != key->end())
                    {
                        throw std::runtime_error("Key already assigned in this layer");
                    }
                }
            }
        }
        auto _before = _keys;
        if (key)
        {
            _keys.insert_or_assign(id, std::move(*key));
        }
        else
        {
            _keys.erase(id);
        }
        try
        {
            Save(layer);
        }
        catch (...)
        {
            _keys = std::move(_before);
            throw;
        }
    }
}
