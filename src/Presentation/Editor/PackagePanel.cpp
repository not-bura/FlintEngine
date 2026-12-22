#include "PackagePanel.h"
#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Filesystem.h"
#include "Domain/Std/Format.h"
#include "Domain/Std/Memory.h"
#include "Domain/Std/Streams.h"
#include "Domain/Std/Text.h"
#include "Win32Text.h"
#include "Infrastructure/IO/TextFile.h"
#include <commdlg.h>

namespace FlintEngine::Editor
{
    PackagePanel::~PackagePanel()
    {
        if (importProcess)
        {
            CloseHandle(importProcess);
        }
    }

    void PackagePanel::StartImport(HWND window, const File& source)
    {
        if (importProcess)
        {
            throw FlintStd::runtime_error("An import is already running");
        }
        stage = FlintStd::filesystem::temp_directory_path() /
                FlintStd::NativeString(FlintStd::format("FlintImport-{}-{}", GetCurrentProcessId(), GetTickCount64()));
        if (!FlintStd::filesystem::create_directory(stage))
        {
            throw FlintStd::runtime_error("Cannot create import folder");
        }
        wchar_t _system[MAX_PATH]{};
        GetSystemDirectoryW(_system, MAX_PATH);
        const auto _shell = FlintStd::wstring(_system) + L"\\WindowsPowerShell\\v1.0\\powershell.exe";
        const auto _base = IO::ExecutableDirectory();
        auto _script = _base.Native() / "tools/ReadPackage.ps1";
        if (!FlintStd::filesystem::exists(_script))
        {
            _script = File(FLINT_ROOT) / "tools/ReadPackage.ps1";
        }
        auto _command = L"powershell.exe -NoProfile -NonInteractive -ExecutionPolicy Bypass "
                        L"-File \"" +
                        _script.wstring() + L"\" -Source \"" + source.wstring() + L"\" -Stage \"" + stage.wstring() +
                        L"\"";
        STARTUPINFOW _startup{ sizeof(STARTUPINFOW) };
        PROCESS_INFORMATION _process{};
        if (!CreateProcessW(_shell.c_str(), _command.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr,
                            _script.parent_path().c_str(), &_startup, &_process))
        {
            FlintStd::filesystem::remove(stage);
            throw FlintStd::runtime_error("Cannot start package import");
        }
        CloseHandle(_process.hThread);
        importProcess = _process.hProcess;
        SetTimer(GetAncestor(window, GA_ROOTOWNER), 5, 250, nullptr);
        status = "Reading package...";
    }

    bool PackagePanel::Poll(HWND window)
    {
        if (!importProcess || WaitForSingleObject(importProcess, 0) != WAIT_OBJECT_0)
        {
            return false;
        }
        KillTimer(window, 5);
        DWORD _code = 1;
        GetExitCodeProcess(importProcess, &_code);
        CloseHandle(importProcess);
        importProcess = nullptr;
        status = "Import failed. Check the URL, Git installation or archive layout.";
        if (!_code)
        {
            try
            {
                const auto _p = store.Import(stage / "content/package.json");
                Reset();
                selected = _p.id;
                version = _p.version;
                status = "Added to registry: " + selected;
            }
            catch (...)
            {
                status = "Invalid package or duplicate version";
            }
        }
        FlintStd::error_code _error;
        FlintStd::filesystem::remove_all(stage, _error);
        return true;
    }

    void PackagePanel::Sync(const Path& project)
    {
        const auto _root = project.Empty() ? File{} : project.Native().parent_path() / L"Packages";
        if (_root != store.root || store.registry.empty())
        {
            const auto _base = IO::ExecutableDirectory();
            store.registry = _base.Native() / L"PackageRegistry";
            store.bundled = _base.Native() / L"assets/packages";
            if (!FlintStd::filesystem::exists(store.bundled))
            {
                store.bundled = File(FLINT_ROOT) / "assets/packages";
            }
            store.root = _root;
            store.Load();
            Reset();
        }
    }

    void PackagePanel::Reset()
    {
        removal = {};
        selected.clear();
        version.clear();
        query.clear();
        status.clear();
        first = offset = source = tab = 0;
        typing = nullptr;
    }

    FlintStd::string PackagePanel::Lower(FlintStd::string value)
    {
        for (::size i = 0; i < value.ByteLength(); ++i)
        {
            auto& c = value.ByteAt(i);
            if (c >= 'A' && c <= 'Z')
            {
                c = static_cast<UTF8Byte>(c + (u8'a' - u8'A'));
            }
        }
        return value;
    }

    bool PackagePanel::Update(const Package& item) const
    {
        return store.resolved.contains(item.id) && store.resolved.at(item.id) != store.Find(item.id)->version;
    }

    FlintEngine::List<const PackagePanel::Package*> PackagePanel::List() const
    {
        FlintEngine::List<const Package*> _list;
        const auto _search = Lower(query);
        FlintStd::string _last;
        for (const auto& item : store.catalog)
        {
            if (item.id == _last)
            {
                continue;
            }
            _last = item.id;
            const bool _installed = store.resolved.contains(item.id);
            if ((source && !_installed) || (source == 2 && !Update(item)) ||
                (source == 3 && !store.direct.contains(item.id)))
            {
                continue;
            }
            const auto* _entry = source == 1 || source == 3 ? store.Find(item.id, store.resolved.at(item.id)) : &item;
            if (_entry && Lower(_entry->title + " " + item.id + " " + _entry->author + " " + _entry->version + " " +
                                _entry->description)
                                  .find(_search) != FlintStd::string::npos)
            {
                _list.push_back(_entry);
            }
        }
        if (sort != 2)
        {
            FlintStd::stable_sort(
                _list.begin(), _list.end(), [&](const auto* a, const auto* b)
                { return sort ? Lower(a->title) > Lower(b->title) : Lower(a->title) < Lower(b->title); });
        }
        return _list;
    }

    bool PackagePanel::Input(HWND window, UINT message, WPARAM key)
    {
        if (typing != window)
        {
            return false;
        }
        if (message == WM_KEYDOWN)
        {
            if (key == 'V' && GetKeyState(VK_CONTROL) < 0 && OpenClipboard(window))
            {
                const auto _data = GetClipboardData(CF_UNICODETEXT);
                if (const auto* _text = static_cast<const wchar_t*>(GlobalLock(_data)))
                {
                    const FlintStd::wstring_view _value(_text);
                    if (_value.size() <= 512 && _value.find_first_of(L"\r\n") == _value.npos)
                    {
                        const auto _clip = Path::FromNative(FlintStd::wstring(_value)).ToUTF8();
                        query = FlintStd::string(_clip.View());
                        first = 0;
                        selected.clear();
                    }
                    GlobalUnlock(_data);
                }
                CloseClipboard();
            }
            if (key == VK_ESCAPE || key == VK_RETURN)
            {
                typing = nullptr;
            }
            return true;
        }
        if (key == VK_BACK && !query.empty())
        {
            query.pop_back();
        }
        else if (key >= 32 && key <= 0xffff && (key < 0xd800 || key > 0xdfff) && query.size() < 160)
        {
            const auto _text = Path::FromNative(FlintStd::wstring(1, static_cast<wchar_t>(key))).ToUTF8();
            query += _text.View();
        }
        first = 0;
        selected.clear();
        return true;
    }

    bool PackagePanel::Contains(UI::Rect area, si4 x, si4 y)
    {
        return x >= area.x && y >= area.y && x < area.x + area.width && y < area.y + area.height;
    }

    bool PackagePanel::Scroll(const UI::Tree& tree, si4 x, si4 y, si4 delta)
    {
        const auto _area = tree.BoundsOf("pkgRows");
        if (!Contains(_area, x, y))
        {
            return false;
        }
        auto& _row = x < _area.x + _area.width / 3 ? first : offset;
        _row = FlintStd::max(0, _row + delta);
        return true;
    }

    void PackagePanel::Add(HWND window)
    {
        wchar_t _name[32768]{};
        OPENFILENAMEW _dialog{};
        _dialog.lStructSize = sizeof(_dialog);
        _dialog.hwndOwner = window;
        _dialog.lpstrFilter = L"Flint packages\0package.json;*.fscript;*.tgz;*.tar.gz;*.zip\0";
        _dialog.lpstrFile = _name;
        _dialog.nMaxFile = 32768;
        _dialog.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
        if (GetOpenFileNameW(&_dialog))
        {
            const auto _ext = Lower(FlintStd::FromNativeString(File(_name).extension().string()));
            if (_ext == ".tgz" || _ext == ".gz" || _ext == ".zip")
            {
                StartImport(window, _name);
                return;
            }
            const auto _p = store.Import(_name);
            Reset();
            selected = _p.id;
            version = _p.version;
            status = "Added to registry: " + selected;
        }
    }

    void PackagePanel::Press(HWND window, FlintStd::string_view id, si4 x, si4 y)
    {
        try
        {
            status.clear();
            if (id == "pkgAdd")
            {
                Add(window);
                return;
            }
            if (id == "pkgRefresh")
            {
                store.Load();
                document.clear();
                status = store.warning.empty() ? "Registry refreshed" : store.warning;
                return;
            }
            if (id == "pkgGit" || id == "pkgName")
            {
                if (id == "pkgGit")
                {
                    if (!query.starts_with("https://") ||
                        query.find_first_not_of(
                            "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-._/:") != query.npos)
                    {
                        typing = window;
                        status = "Paste an HTTPS Git URL into search, then click + Git URL";
                        return;
                    }
                    StartImport(window, ToWide(query));
                    return;
                }
                const auto _at = query.find('@');
                const auto* _package = store.Find(query.substr(0, _at), _at == query.npos ? "" : query.substr(_at + 1));
                if (!_package)
                {
                    typing = window;
                    status = "Enter a registered name or name@version, then click + By name";
                    return;
                }
                const auto _id = _package->id;
                store.Change(*_package, false);
                Reset();
                selected = _id;
                status = "Installed: " + selected;
                return;
            }
            for (const auto& button : buttons)
            {
                if (!Contains(button.bounds, x, y))
                {
                    continue;
                }
                const auto _action = button.action;
                const auto _value = button.value;
                const auto* _item = store.Find(selected, version);
                if (_action == "search")
                {
                    typing = window;
                }
                else if (_action == "clear")
                {
                    query.clear();
                    first = 0;
                }
                else if (_action == "source")
                {
                    source = FlintStd::stoi(FlintStd::NativeString(_value));
                    selected.clear();
                    first = 0;
                }
                else if (_action == "sort")
                {
                    sort = (sort + 1) % 3;
                    first = 0;
                }
                else if (_action == "select" || _action == "dependency")
                {
                    if (_action == "dependency")
                    {
                        Reset();
                    }
                    selected = _value;
                    version.clear();
                    tab = offset = 0;
                }
                else if (_action == "tab")
                {
                    tab = FlintStd::stoi(FlintStd::NativeString(_value));
                    offset = 0;
                    document.clear();
                }
                else if (_action == "version")
                {
                    version = _value;
                    offset = tab = 0;
                }
                else if (_item && (_action == "install" || _action == "remove"))
                {
                    if (_action == "remove")
                    {
                        removal = { window, store.root, selected, store.direct.at(selected) };
                        return;
                    }
                    store.Change(*_item, false);
                    status = "Installed: " + selected;
                    version.clear();
                }
                else if (_item && _action == "sample")
                {
                    if (store.root.empty())
                    {
                        throw FlintStd::runtime_error("Save a project before importing samples");
                    }
                    const auto _target =
                        store.root.parent_path() / "Samples" / FlintStd::NativeString(_item->id + "@" + _item->version);
                    FlintStd::filesystem::create_directories(_target);
                    FlintStd::filesystem::copy_file(_item->source.parent_path() / "Samples~" / ToWide(_value),
                                                    _target / ToWide(_value));
                    status = "Imported into Samples: " + _value;
                }
                return;
            }
        }
        catch (const FlintStd::filesystem::filesystem_error&)
        {
            status = "File operation failed. Check permissions or duplicate versions.";
        }
        catch (const FlintStd::exception& error)
        {
            status = error.what();
        }
        catch (...)
        {
            status = "Invalid package.json. Check name, version and dependencies.";
        }
    }

    void PackagePanel::Emit(UI::DrawCommandBuffer& buffer, const UI::Tree& tree)
    {
        buttons.clear();
        const auto _area = tree.BoundsOf("pkgRows");
        const si4 _w = _area.width, _h = _area.height, _split = _w / 3;
        const Color32 _base{ 30, 35, 43, 255 }, _bar{ 42, 49, 60, 255 }, _active{ 30, 87, 104, 255 };
        const Color32 _text{ 219, 226, 235, 255 }, _accent{ 122, 219, 229, 255 }, _dim{ 161, 176, 195, 255 };
        const auto _cell = [&](si4 x, si4 y, si4 width, si4 height, FlintStd::string label, Color32 bg, Color32 fg,
                               FlintStd::string action = {}, FlintStd::string value = {})
        {
            if (width <= 1 || height < 1 || y + height > _h || x + width > _w)
            {
                return;
            }
            const UI::Rect _bounds{ _area.x + x, _area.y + y, width - 1, height - 1 };
            UI::Style _style;
            _style.background = bg;
            _style.color = fg;
            buffer.Add(_bounds, _style, UI::Text{ FlintStd::make_shared<const UTF8Text>(FlintStd::move(label)) });
            if (!action.empty())
            {
                buttons.push_back({ _bounds, action, value });
            }
        };

        const auto _list = List();
        const auto _rows = FlintStd::max(0, (_h - 85) / 44);
        first = FlintStd::clamp(first, 0, FlintStd::max(0, static_cast<si4>(_list.size()) - _rows));
        const auto _found =
            FlintStd::find_if(_list.begin(), _list.end(), [&](const Package* p) { return p->id == selected; });
        const auto* _current = _found == _list.end() ? (_list.empty() ? nullptr : _list.front()) : *_found;
        if (_found == _list.end())
        {
            selected = _current ? _current->id : "";
            version.clear();
            offset = tab = 0;
        }
        if (_current && !version.empty() && store.Find(selected, version))
        {
            _current = store.Find(selected, version);
        }
        _cell(0, 0, _w - 48, 32,
              typing          ? query + "|"
              : query.empty() ? "Search name, ID, version or author"
                              : query,
              _base, typing ? _accent : _text, "search");
        _cell(_w - 48, 0, 48, 32, "Clear", _bar, _dim, "clear");
        for (si4 i = 0; i < 4; ++i)
        {
            _cell(i * _w / 4, 32, _w / 4, 28, sources[i], source == i ? _active : _bar, _text, "source",
                  FlintStd::to_string(i));
        }
        for (si4 i = 0; i < _rows && first + i < static_cast<si4>(_list.size()); ++i)
        {
            const auto& _item = *_list[first + i];
            const auto _bg = selected == _item.id ? _active : _base;
            const auto _state = Update(_item)                       ? "Update available"
                                : store.resolved.contains(_item.id) ? "Installed"
                                                                    : "";
            _cell(0, 60 + i * 44, _split, 23, _item.title, _bg, _text, "select", _item.id);
            _cell(0, 83 + i * 44, _split, 21,
                  (_item.legacy ? "Script" : _item.version) + FlintStd::string("   ") + _state, _bg, _accent, "select",
                  _item.id);
        }
        _cell(0, _h - 24, _split, 24, FlintStd::format("{} packages  /  Sort: {}", _list.size(), sorts[sort]), _bar,
              _accent, "sort");
        _cell(_split, _h - 24, _w - _split, 24,
              !status.empty()          ? status
              : !store.warning.empty() ? store.warning
              : store.root.empty()     ? "Open or save a project to install packages"
                                       : "Project ready",
              _bar, _accent);
        const auto _width = _w - _split;
        if (!_current)
        {
            _cell(_split, 70, _width, 28,
                  !query.empty() ? "No matches"
                  : source == 2  ? "No updates available"
                  : source       ? "No packages installed"
                                 : "Add package.json or a .fscript file to get started",
                  _base, _dim);
            return;
        }
        const auto& _p = *_current;
        const bool _installed = store.resolved.contains(selected);
        const auto _pin = _installed ? store.resolved.at(selected) : "";
        const bool _same = _installed && _pin == _p.version;
        const bool _direct = store.direct.contains(selected);
        _cell(_split, 60, _width, 30, _p.title + "   " + _p.version, _base, _accent);
        _cell(_split, 90, _width, 24, _p.id + "   " + _p.author, _base, _dim);
        const bool _restore = _same && !_p.local;
        const auto _label = _restore                                      ? "Restore"
                            : !_installed                                 ? "Install"
                            : !_direct                                    ? "Dependency"
                            : _same                                       ? "Installed"
                            : _p.version == store.Find(selected)->version ? "Update"
                                                                          : "Switch version";
        const bool _enable = !_installed || (_direct && (!_same || _restore));
        _cell(_split, 114, _width / 2, 30, _label, _enable ? _active : _base, _text, _enable ? "install" : "");
        _cell(_split + _width / 2, 114, _width / 2, 30, "Remove", _direct ? _bar : _base, _direct ? _text : _dim,
              _direct ? "remove" : "");
        const si4 _cols = _width >= 560 ? 6 : 3;
        for (si4 i = 0; i < 6; ++i)
        {
            _cell(_split + (i % _cols) * _width / _cols, 146 + (i / _cols) * 27, _width / _cols, 27, tabs[i],
                  tab == i ? _active : _bar, _text, "tab", FlintStd::to_string(i));
        }
        const auto _top = 150 + 6 / _cols * 27;
        const auto _capacity = FlintStd::max(0, (_h - _top - 24) / 25);
        FlintEngine::List<FlintEngine::Array<FlintStd::string, 3>> _lines;
        const auto _line = [&](FlintStd::string text, FlintStd::string action = {}, FlintStd::string value = {})
        { _lines.push_back({ text, action, value }); };
        if (tab == 1)
        {
            for (const auto& item : store.catalog)
            {
                if (item.id == selected)
                {
                    _line(item.legacy ? "Standalone script"
                                      : item.version + (_installed && item.version == _pin ? "    Installed"
                                                                                           : "    Select version"),
                          "version", item.version);
                }
            }
        }
        else if (tab == 2)
        {
            _line("Requires");
            for (const auto& [id, pin] : _p.dependencies)
            {
                const bool _available = store.Find(id, pin) != nullptr;
                _line(id + "   " + pin + (_available ? "" : "   Missing"), _available ? "dependency" : "", id);
            }
            _line("Required by");
            for (const auto& item : store.catalog)
            {
                if (item.dependencies.contains(selected) && item.dependencies.at(selected) == _p.version)
                {
                    _line(item.title + "   " + item.version, "dependency", item.id);
                }
            }
        }
        else if (tab == 5)
        {
            FlintStd::error_code _error;
            if (!_p.legacy)
            {
                for (const auto& item :
                     FlintStd::filesystem::directory_iterator(_p.source.parent_path() / "Samples~", _error))
                {
                    if (item.path().extension() == ".fscript" && item.is_regular_file(_error))
                    {
                        const auto _name = Path::FromNative(item.path().filename()).ToUTF8();
                        _line("Import   " + FlintStd::string(_name.View()), "sample", FlintStd::string(_name.View()));
                    }
                }
            }
            if (_lines.empty())
            {
                _line("No samples included");
            }
        }
        else
        {
            if (tab == 0)
            {
                _line(_installed ? "In project   " + _pin + (_direct ? "   Direct" : "   Dependency")
                                 : "Not installed");
                _line("Description");
                document = _p.description;
            }
            else if (document.empty())
            {
                try
                {
                    document =
                        _p.legacy
                            ? ""
                            : PackageStore::Read(_p.source.parent_path() / (tab == 3 ? "README.md" : "CHANGELOG.md"));
                    UTF8Text _validated(document);
                }
                catch (...)
                {
                    document.clear();
                }
            }
            FlintStd::istringstream _input(document.empty() ? "No information provided"
                                                            : FlintStd::NativeString(document));
            FlintStd::string _row;
            while (FlintStd::getline(_input, _row))
            {
                const size _limit = FlintStd::max(10, _width / 9);
                FlintStd::string_view _rest(_row);
                while (_rest.size() > _limit)
                {
                    auto _end = _limit;
                    while (_end && (static_cast<ui1>(_rest.ByteAt(_end)) & 0xc0) == 0x80)
                    {
                        --_end;
                    }
                    _line(FlintStd::string(_rest.substr(0, _end)));
                    _rest.remove_prefix(_end);
                }
                _line(FlintStd::string(_rest));
            }
        }
        offset = FlintStd::clamp(offset, 0, FlintStd::max(0, static_cast<si4>(_lines.size()) - _capacity));
        for (si4 i = 0; i < _capacity && i + offset < static_cast<si4>(_lines.size()); ++i)
        {
            const auto& _lineData = _lines[i + offset];
            _cell(_split, _top + 25 * i, _width, 25, _lineData[0], _base, _lineData[1].empty() ? _text : _accent,
                  _lineData[1], _lineData[2]);
        }
    }
}
