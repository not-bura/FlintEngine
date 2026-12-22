#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Filesystem.h"
#include "Domain/Std/Streams.h"
#include "Domain/Std/Text.h"
#include "Domain/Std/Values.h"

#include "PackageStore.h"
#include <windows.h>
#include <winrt/Windows.Data.Json.h>
#include <winrt/Windows.Foundation.Collections.h>
#include <algorithm>
#include <charconv>
#include <fstream>
#include <functional>
#include <set>

namespace FlintEngine::Editor
{
    namespace
    {
        namespace fs = FlintStd::filesystem;
        using namespace winrt::Windows::Data::Json;
        using File = PackageStore::File;
        using Package = PackageStore::Package;
        using Versions = PackageStore::Versions;

        void Require(bool valid, const FlintStd::string& reason)
        {
            if (!valid)
            {
                throw FlintStd::runtime_error(reason.c_str());
            }
        }

        FlintStd::string FromWide(FlintStd::wstring_view value)
        {
            return FlintStd::FromNativeString(winrt::to_string(value));
        }

        winrt::hstring ToHString(FlintStd::string_view value)
        {
            return winrt::to_hstring(FlintStd::NativeString(value));
        }

        FlintStd::string Utf8(const File& path)
        {
            return FromWide(path.wstring());
        }

        bool Linked(const File& file)
        {
            return (GetFileAttributesW(file.c_str()) & FILE_ATTRIBUTE_REPARSE_POINT) != 0;
        }

        FlintEngine::Array<ui4, 3> Validate(const FlintStd::string& id, FlintStd::string_view version)
        {
            Require(!id.empty() && id.size() <= 128 && id.front() != '.' && id.back() != '.' &&
                    id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789._-") == FlintStd::string::npos,
                    "Invalid package name: " + id);
            FlintEngine::Array<ui4, 3> _parts{};
            for (size i = 0; i < 3; ++i)
            {
                const auto _end = version.find('.');
                const auto _field = version.substr(0, _end);
                const auto _result = FlintStd::from_chars(_field.data(), _field.data() + _field.size(), _parts[i]);
                Require((_end == version.npos) == (i == 2) && _result.ec == FlintStd::errc{} &&
                        _result.ptr == _field.data() + _field.size() && FlintStd::to_string(_parts[i]) == _field,
                        "Expected major.minor.patch for " + id);
                if (i < 2)
                {
                    version.remove_prefix(_end + 1);
                }
            }
            return _parts;
        }

        Versions Dependencies(const JsonObject& data, const wchar_t* field)
        {
            Versions _items;
            if (data.HasKey(field))
            {
                for (const auto& item : data.GetNamedObject(field))
                {
                    const FlintStd::string _id = FromWide(item.Key());
                    const FlintStd::string _version = FromWide(item.Value().GetString());
                    Validate(_id, _version);
                    _items.emplace(_id, _version);
                }
            }
            return _items;
        }

        Package Parse(const File& file)
        {
            Package _p;
            _p.source = file;
            Require(!Linked(file), "Missing or linked package");
            if (_wcsicmp(file.extension().c_str(), L".fscript") == 0)
            {
                _p.legacy = true;
                _p.title = Utf8(file.stem());
                _p.id = "file:" + Utf8(file.filename());
                _p.description = "Standalone FlintScript";
                return _p;
            }

            Require(file.filename() == L"package.json", "Select package.json or a .fscript file");
            const auto _json = JsonObject::Parse(ToHString(PackageStore::Read(file)));
            _p.id = FromWide(_json.GetNamedString(L"name"));
            _p.version = FromWide(_json.GetNamedString(L"version"));
            _p.number = Validate(_p.id, _p.version);
            _p.title = FromWide(_json.GetNamedString(L"displayName", ToHString(_p.id)));
            _p.description = FromWide(_json.GetNamedString(L"description", L""));
            if (_json.HasKey(L"author"))
            {
                const auto _author = _json.GetNamedValue(L"author");
                _p.author = FromWide(_author.ValueType() == JsonValueType::Object ?
                    _author.GetObject().GetNamedString(L"name", L"") : _author.GetString());
            }
            _p.dependencies = Dependencies(_json, L"dependencies");
            return _p;
        }

        void Copy(const Package& package, const File& destination)
        {
            fs::create_directories(destination);
            Require(!Linked(destination), "Linked package directory");
            if (package.legacy)
            {
                fs::copy_file(package.source, destination / package.source.filename());
                return;
            }
            const auto _target = destination / FlintStd::NativeString(package.id + "@" + package.version);
            for (auto dir = fs::canonical(destination); ; dir = dir.parent_path())
            {
                Require(!fs::equivalent(dir, package.source.parent_path()), "Choose a separate package folder");
                if (dir == dir.root_path())
                {
                    break;
                }
            }
            Require(!fs::exists(_target), "Version already exists");
            const auto _stage = destination / (L".import-" + FlintStd::to_wstring(GetCurrentProcessId()));
            Require(fs::create_directory(_stage), "Import in progress or stale staging folder");
            try
            {
                const auto _base = package.source.parent_path();
                for (const auto& item : fs::recursive_directory_iterator(_base))
                {
                    const auto _relative = item.path().lexically_relative(_base);
                    Require(!Linked(item.path()), "Linked package files are unsupported");
                    if (!item.is_regular_file())
                    {
                        continue;
                    }
                    const auto _ext = item.path().extension();
                    if (_relative == L"package.json" || _ext == L".md" || _ext == L".fscript")
                    {
                        fs::create_directories((_stage / _relative).parent_path());
                        fs::copy_file(item.path(), _stage / _relative);
                    }
                }
                fs::rename(_stage, _target);
            }
            catch (...)
            {
                fs::remove_all(_stage);
                throw;
            }
        }

        JsonObject Encode(const Versions& versions)
        {
            JsonObject _json;
            for (const auto& [id, version] : versions)
            {
                _json.SetNamedValue(ToHString(id), JsonValue::CreateStringValue(ToHString(version)));
            }
            return _json;
        }
    }

    FlintStd::string PackageStore::Read(const File& file)
    {
        FlintStd::ifstream _in(file, FlintStd::ios::binary | FlintStd::ios::ate);
        const auto _length = _in.tellg();
        Require(_length >= 0 && _length <= 1024 * 1024, "Missing or oversized document");
        FlintStd::string _text(static_cast<size>(_length), '\0');
        Require(static_cast<bool>(_in.seekg(0).read(_text.Bytes(), _length)), "Read failed");
        if (_text.starts_with("\xef\xbb\xbf"))
        {
            _text.erase(0, 3);
        }
        return _text;
    }

    const PackageStore::Package* PackageStore::Find(const FlintStd::string& id, const FlintStd::string& version) const
    {
        for (const auto& item : catalog)
        {
            if (item.id == id && (version.empty() || item.version == version))
            {
                return &item;
            }
        }
        return nullptr;
    }

    void PackageStore::Load()
    {
        catalog.clear();
        direct.clear();
        resolved.clear();
        warning.clear();
        blocked = false;
        try
        {
            const auto _manifest = root / L"manifest.json";
            if (!root.empty() && fs::exists(_manifest))
            {
                const auto _data = JsonObject::Parse(ToHString(Read(_manifest)));
                Require(_data.HasKey(L"resolved") && _data.HasKey(L"dependencies"), "Unknown manifest format");
                direct = Dependencies(_data, L"dependencies");
                resolved = Dependencies(_data, L"resolved");
            }
            const auto _scan = [&](const File& folder, bool scriptsOnly, bool local)
            {
                if (!fs::exists(folder))
                {
                    return;
                }
                Require(!Linked(folder), "Linked directory");
                for (const auto& item : fs::directory_iterator(folder))
                {
                    if (Linked(item.path()))
                    {
                        continue;
                    }
                    const bool _folder = item.is_directory();
                    if (_folder ? scriptsOnly || !fs::exists(item.path() / "package.json") :
                        _wcsicmp(item.path().extension().c_str(), L".fscript") != 0)
                    {
                        continue;
                    }
                    try
                    {
                        auto _p = Parse(_folder ? item.path() / "package.json" : item.path());
                        if (_folder && Utf8(item.path().filename()) != _p.id + "@" + _p.version)
                        {
                            continue;
                        }
                        _p.local = local;
                        if (local && _p.legacy)
                        {
                            resolved[_p.id] = direct[_p.id] = "";
                        }
                        if (!Find(_p.id, _p.version))
                        {
                            catalog.push_back(FlintStd::move(_p));
                        }
                    }
                    catch (...)
                    {
                        warning = "Invalid package: " + Utf8(item.path().filename());
                    }
                }
            };
            if (!root.empty())
            {
                _scan(root, true, true);
                _scan(root / "Cache", false, true);
                _scan(root / "Registry", false, false);
            }
            _scan(registry, false, false);
            if (!bundled.empty())
            {
                _scan(bundled, false, false);
            }
            FlintStd::sort(catalog.begin(), catalog.end(), [](const auto& a, const auto& b)
            {
                return a.id == b.id ? a.number > b.number : a.id < b.id;
            });
            for (const auto& [id, version] : resolved)
            {
                const auto* _entry = Find(id, version);
                if (!_entry || !_entry->local)
                {
                    warning = "Missing in project: " + id + "@" + version + ". Reinstall by name.";
                    break;
                }
            }
        }
        catch (...)
        {
            blocked = true;
            warning = "Cannot read registry or Packages/manifest.json. Changes blocked.";
        }
    }

    PackageStore::Package PackageStore::Import(const File& source)
    {
        const auto _package = Parse(source);
        Copy(_package, registry);
        Load();
        return _package;
    }

    void PackageStore::Change(const Package& package, bool remove)
    {
        Require(!root.empty(), "Open or save a project first");
        Require(!blocked, warning);
        fs::create_directories(root);
        Require(!Linked(root), "Linked project directory");
        if (package.legacy)
        {
            if (remove)
            {
                Require(package.source.parent_path() == root && fs::is_regular_file(package.source), "Invalid script");
                fs::remove(package.source);
            }
            else
            {
                Copy(package, root);
            }
            Load();
            return;
        }

        Versions _requested, _resolved;
        for (const auto& [id, version] : direct)
        {
            if (!version.empty() && id != package.id)
            {
                _requested[id] = version;
            }
        }
        if (!remove)
        {
            _requested[package.id] = package.version;
        }
        FlintStd::set<FlintStd::string> _visiting;
        FlintStd::function<void(const FlintStd::string&, const FlintStd::string&)> _visit;
        _visit = [&](const auto& id, const auto& version)
        {
            Require(!_visiting.contains(id), "Dependency cycle: " + id);
            if (_resolved.contains(id))
            {
                Require(_resolved.at(id) == version, "Version conflict: " + id);
                return;
            }
            const auto* _p = Find(id, version);
            Require(_p != nullptr, "Missing package: " + id + "@" + version);
            _visiting.insert(id);
            for (const auto& [child, pin] : _p->dependencies)
            {
                _visit(child, pin);
            }
            _visiting.erase(id);
            _resolved[id] = version;
        };
        for (const auto& [id, version] : _requested)
        {
            _visit(id, version);
        }
        for (const auto& [id, version] : _resolved)
        {
            const auto& _p = *Find(id, version);
            if (!_p.local)
            {
                Copy(_p, root / "Cache");
            }
        }

        JsonObject _manifest;
        _manifest.SetNamedValue(L"dependencies", Encode(_requested));
        _manifest.SetNamedValue(L"resolved", Encode(_resolved));
        const auto _temp = root / L"manifest.json.tmp";
        Require(!fs::exists(_temp), "Manifest write already in progress");
        FlintStd::ofstream _out(_temp, FlintStd::ios::binary);
        _out << winrt::to_string(_manifest.Stringify()) << '\n';
        _out.close();
        if (!_out || !MoveFileExW(_temp.c_str(), (root / "manifest.json").c_str(), MOVEFILE_REPLACE_EXISTING))
        {
            fs::remove(_temp);
            throw FlintStd::runtime_error("Cannot save manifest");
        }
        Load();
    }
}
