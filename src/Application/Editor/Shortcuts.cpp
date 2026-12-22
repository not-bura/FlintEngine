#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Streams.h"
#include "Domain/Std/Text.h"
#include "Domain/Std/Values.h"

#include "Shortcuts.h"
#include "Domain/Version.h"
#include <algorithm>
#include <sstream>
#include <stdexcept>

namespace FlintEngine::Editor
{
    Shortcuts::Shortcuts(ProjectStorage& storage)
        : m_storage(storage)
    {
        auto& _keys = At(Layer::Default).keys;
        _keys[UTF8Text("new-project")].emplace_back("Ctrl+N");
        _keys[UTF8Text("open-project")].emplace_back("Ctrl+O");
        _keys[UTF8Text("save-project")].emplace_back("Ctrl+S");
        _keys[UTF8Text("save-as")].emplace_back("Ctrl+Shift+S");
        _keys[UTF8Text("reload")].emplace_back("F5");
        _keys[UTF8Text("undo")].emplace_back("Ctrl+Z");
        _keys[UTF8Text("redo")].emplace_back("Ctrl+Y");
        _keys[UTF8Text("undo")].emplace_back("MouseBack");
        _keys[UTF8Text("redo")].emplace_back("MouseForward");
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
        Load(Layer::Editor, FlintStd::move(editor));
        Load(Layer::Personal, FlintStd::move(personal));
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
            if (!_personal.Empty())
            {
                ReadUser(Path::FromUTF8(_personal.ToUTF8() + UTF8Text(".state")));
            }
            return;
        }
        Load(Layer::Project, Path::FromUTF8(file.ToUTF8() + UTF8Text(".shortcuts")));
        if (!_personal.Empty())
        {
            const auto _folder = Path::FromUTF8(file.ToUTF8() + UTF8Text(".user"));
            const auto _sid = _personal.Parent().Stem();
            ReadUser(_folder.Join(_sid.Empty() ? _personal.Stem() : _sid).Join(UTF8Text("Shortcuts.cfg")));
        }
    }

    namespace
    {
        template <typename T> void ReadFlag(FlintStd::istream& input, const FlintStd::string& tag, T& settings)
        {
            ui4 _index{};
            FlintStd::string _id, _key;
            if (!(input >> _index) || _index >= settings.size())
            {
                throw FlintStd::runtime_error("Invalid shortcut layer");
            }
            auto& _entry = settings[_index];
            if (tag == "off")
            {
                _entry.enabled = false;
            }
            else if (tag == "mute" && (input >> _id >> _key))
            {
                _entry.muted.emplace(UTF8Text(_id), UTF8Text(_key));
            }
            else if ((tag == "ignore" || tag == "except") && (input >> _id))
            {
                _entry.exceptions.emplace(_id);
            }
            else
            {
                throw FlintStd::runtime_error("Unknown shortcut preference");
            }
        }
    }

    void Shortcuts::ReadUser(const Path& path)
    {
        if (m_storage.Exists(path))
        {
            const auto _data = m_storage.Read(path);
            FlintStd::istringstream _in{ FlintStd::NativeString(_data.View()) };
            FlintStd::string _tag, _version;
            if (!(_in >> _tag >> _version) || _tag != "FlintShortcutUser" || Version::Parse(_version) != ShortcutUserVersion)
            {
                throw FlintStd::runtime_error("Invalid user shortcut preferences");
            }
            UserSettings _next{};
            while (_in >> _tag)
            {
                ReadFlag(_in, _tag, _next);
            }
            m_user = FlintStd::move(_next);
        }
        m_userPath = path;
    }

    void Shortcuts::Load(Layer layer, Path path)
    {
        Settings _next;
        _next.path = FlintStd::move(path);
        if (m_storage.Exists(_next.path))
        {
            const auto _data = m_storage.Read(_next.path);
            FlintStd::istringstream _in{ FlintStd::NativeString(_data.View()) };
            FlintStd::string _tag, _id, _key;
            FlintStd::string _version;
            if (!(_in >> _tag >> _version) || _tag != "FlintShortcuts" || Version::Parse(_version) != ShortcutsVersion)
            {
                throw FlintStd::runtime_error("Invalid shortcut file");
            }
            while (_in >> _tag)
            {
                if (_tag == "base" && (_in >> _id))
                {
                    const UTF8Text _command(_id);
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
                        throw FlintStd::runtime_error("Invalid shortcut assignment");
                    }
                    const UTF8Text _command(_id);
                    auto [_entry, _inserted] = _next.keys.try_emplace(_command);
                    auto& _list = _entry->second;
                    if (_inserted && _tag != "bind")
                    {
                        if (const auto* _base = Get(Layer::Default, _command))
                        {
                            _list = *_base;
                        }
                    }
                    const UTF8Text _binding(_key);
                    if (_tag == "drop")
                    {
                        FlintStd::erase(_list, _binding);
                    }
                    else if (_key != "-" && FlintStd::ranges::find(_list, _binding) == _list.end())
                    {
                        _list.push_back(_binding);
                    }
                }
                else
                {
                    throw FlintStd::runtime_error("Invalid shortcut setting");
                }
            }
        }
        At(layer) = FlintStd::move(_next);
    }

    void Shortcuts::Save(Layer layer) const
    {
        const auto& _settings = At(layer);
        FlintStd::ostringstream _out;
        _out << "FlintShortcuts " << ShortcutsVersion.ToString() << '\n';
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
                    if (FlintStd::ranges::find(keys, key) != keys.end())
                    {
                        _retained.push_back(key);
                    }
                }
            }
            const bool _delta = !_retained.empty() && FlintStd::equal(_retained.begin(), _retained.end(), keys.begin());
            if (_delta)
            {
                for (const auto& key : *_base)
                {
                    if (FlintStd::ranges::find(keys, key) == keys.end())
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
        m_storage.Write(_settings.path, UTF8Text(FlintStd::FromNativeString(_out.str())), true);
    }

    void Shortcuts::SaveUser(const Path& path, const UserSettings& settings) const
    {
        if (path.Empty())
        {
            throw FlintStd::runtime_error("User preferences unavailable");
        }
        FlintStd::ostringstream _out;
        _out << "FlintShortcutUser " << ShortcutUserVersion.ToString() << '\n';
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
        m_storage.Write(path, UTF8Text(FlintStd::FromNativeString(_out.str())), true);
    }

    void Shortcuts::CommitUser(UserSettings next)
    {
        SaveUser(m_userPath, next);
        m_user = FlintStd::move(next);
    }

    bool Shortcuts::Available(Layer layer) const
    {
        return layer == Layer::Default || !At(layer).path.Empty();
    }

    bool Shortcuts::Enabled(Layer layer) const
    {
        return Available(layer) && m_user.at(static_cast<ui4>(layer)).enabled;
    }

    bool Shortcuts::Ignored(Layer layer, const UTF8Text& id) const
    {
        return !Enabled(layer, id);
    }

    bool Shortcuts::Enabled(Layer layer, const UTF8Text& id) const
    {
        const auto& _flags = m_user.at(static_cast<ui4>(layer));
        return Available(layer) && (_flags.enabled != _flags.exceptions.contains(id));
    }

    const Shortcuts::Keys* Shortcuts::Get(Layer layer, const UTF8Text& id) const
    {
        const auto& _keys = At(layer).keys;
        const auto _found = _keys.find(id);
        return _found == _keys.end() ? nullptr : &_found->second;
    }

    FlintStd::optional<Shortcuts::Layer> Shortcuts::ActiveLayer(const UTF8Text& id) const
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

    bool Shortcuts::Muted(Layer layer, const UTF8Text& id, const UTF8Text& key) const
    {
        return m_user.at(static_cast<ui4>(layer)).muted.contains({ id, key });
    }

    bool Shortcuts::Conflict(Layer layer, const UTF8Text& id, const UTF8Text& key) const
    {
        for (auto scope : Layers)
        {
            if (scope > layer)
            {
                break;
            }
            for (const auto& [other, keys] : At(scope).keys)
            {
                if (other != id && FlintStd::ranges::find(keys, key) != keys.end() && ActiveLayer(other) == scope &&
                    !Muted(scope, other, key))
                {
                    return true;
                }
            }
        }
        return false;
    }

    Shortcuts::Keys Shortcuts::ActiveKeys(const UTF8Text& id) const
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
        CommitUser(FlintStd::move(_next));
    }

    void Shortcuts::Toggle(Layer layer, const UTF8Text& id)
    {
        auto _next = m_user;
        auto& _exceptions = _next.at(static_cast<ui4>(layer)).exceptions;
        if (!_exceptions.erase(id))
        {
            _exceptions.insert(id);
        }
        CommitUser(FlintStd::move(_next));
    }

    void Shortcuts::ToggleKey(Layer layer, const UTF8Text& id, const UTF8Text& key)
    {
        auto _next = m_user;
        auto& _muted = _next.at(static_cast<ui4>(layer)).muted;
        if (!_muted.erase({ id, key }))
        {
            _muted.emplace(id, key);
        }
        CommitUser(FlintStd::move(_next));
    }

    void Shortcuts::Assign(Layer layer, const UTF8Text& id, FlintStd::optional<UTF8Text> key)
    {
        if (!key)
        {
            Store(layer, id, FlintStd::nullopt);
            return;
        }
        Store(layer, id, key->Empty() ? Keys{} : Keys{ *key });
    }

    void Shortcuts::EditKey(Layer layer, const UTF8Text& id, size index, FlintStd::optional<UTF8Text> key)
    {
        const auto* _old = Get(layer, id);
        auto _list = _old ? *_old : Keys{};
        if (index > _list.size())
        {
            throw FlintStd::out_of_range("Invalid shortcut index");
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
            const auto _match = FlintStd::ranges::find(_list, *key);
            if (key->Empty() || (_match != _list.end() && _match != _list.begin() + index))
            {
                throw FlintStd::runtime_error("Key already registered");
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
        Store(layer, id, _list.empty() ? FlintStd::nullopt : FlintStd::optional{ FlintStd::move(_list) });
    }

    void Shortcuts::Store(Layer layer, const UTF8Text& id, FlintStd::optional<Keys> key)
    {
        if (layer == Layer::Default || !Available(layer))
        {
            throw FlintStd::runtime_error("Read-only shortcut layer");
        }
        auto& _keys = At(layer).keys;
        if (key)
        {
            for (const auto& [other, bindings] : _keys)
            {
                for (const auto& binding : bindings)
                {
                    if (other != id && FlintStd::ranges::find(*key, binding) != key->end())
                    {
                        throw FlintStd::runtime_error("Key already assigned in this layer");
                    }
                }
            }
        }
        auto _before = _keys;
        if (key)
        {
            _keys.insert_or_assign(id, FlintStd::move(*key));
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
            _keys = FlintStd::move(_before);
            throw;
        }
    }
}
