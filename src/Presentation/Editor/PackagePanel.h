#pragma once
#include <filesystem>
#include <format>

namespace FlintEngine::Editor
{
    struct PackagePanel
    {
        using File = std::filesystem::path;
        File root;
        std::vector<File> entries;
        size selected = 0;
        bool installed = false;
        std::string error;

        File Directory() const
        {
            return installed ? root : root / L"Registry";
        }

        void Refresh(const File& focus = {})
        {
            entries.clear();
            selected = 0;
            error.clear();
            if (root.empty())
            {
                error = "Open a project first";
                return;
            }
            try
            {
                if (!std::filesystem::exists(Directory()))
                {
                    return;
                }
                for (const auto& item : std::filesystem::directory_iterator(Directory()))
                {
                    if (item.is_regular_file() && !item.is_symlink() &&
                        _wcsicmp(item.path().extension().c_str(), L".fscript") == 0)
                    {
                        entries.push_back(item.path().filename());
                    }
                }
                std::sort(entries.begin(), entries.end());
                const auto _match = std::find(entries.begin(), entries.end(), focus);
                if (_match != entries.end())
                {
                    selected = _match - entries.begin();
                }
            }
            catch (const std::exception&)
            {
                entries.clear();
                error = "Cannot read package directory";
            }
        }

        void Sync(const Path& project)
        {
            const auto _root = project.Empty() ? File{} : project.Native().parent_path() / L"Packages";
            if (_root != root)
            {
                root = _root;
                installed = false;
                Refresh();
            }
        }

        void Press(HWND window, std::string_view id)
        {
            if (root.empty())
            {
                return;
            }
            try
            {
                if (id == "pkgAdd")
                {
                    wchar_t _name[32768]{};
                    OPENFILENAMEW _dialog{};
                    _dialog.lStructSize = sizeof(_dialog);
                    _dialog.hwndOwner = window;
                    _dialog.lpstrFilter = L"FlintScript (*.fscript)\0*.fscript\0";
                    _dialog.lpstrFile = _name;
                    _dialog.nMaxFile = 32768;
                    _dialog.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
                    if (GetOpenFileNameW(&_dialog))
                    {
                        const File _source(_name);
                        if (_wcsicmp(_source.extension().c_str(), L".fscript") != 0)
                        {
                            MessageBoxW(window, L"Choose a .fscript file.", L"Packages", MB_ICONWARNING);
                            return;
                        }
                        std::filesystem::create_directories(root / L"Registry");
                        std::filesystem::copy_file(_source, root / L"Registry" / _source.filename());
                        installed = false;
                        Refresh(_source.filename());
                    }
                }
                else if (id == "pkgRegistry" || id == "pkgInstalled" || id == "pkgRefresh")
                {
                    if (id != "pkgRefresh")
                    {
                        installed = id == "pkgInstalled";
                    }
                    Refresh();
                }
                else if (!entries.empty())
                {
                    const auto _name = entries[selected];
                    if (id == "pkgNext" || id == "pkgPrev")
                    {
                        selected = (selected + (id == "pkgNext" ? 1 : entries.size() - 1)) % entries.size();
                    }
                    else if (id == "pkgInstall" && !installed)
                    {
                        std::filesystem::copy_file(Directory() / _name, root / _name);
                        installed = true;
                        Refresh(_name);
                    }
                    else if (id == "pkgRemove" && installed)
                    {
                        const auto _prompt = L"Delete this installed script?\n" + (root / _name).wstring();
                        if (MessageBoxW(window, _prompt.c_str(), L"Packages", MB_YESNO | MB_DEFBUTTON2) == IDYES)
                        {
                            std::filesystem::remove(root / _name);
                            Refresh();
                        }
                    }
                    else
                    {
                        MessageBoxW(window, installed ? L"Install from Registry." : L"Remove from In Project.",
                                    L"Packages", MB_ICONINFORMATION);
                    }
                }
            }
            catch (const std::filesystem::filesystem_error&)
            {
                MessageBoxW(window, L"Check file permissions and duplicate names.", L"Packages", MB_ICONWARNING);
                Refresh();
            }
        }

        void Select(UI::Rect area, si4 y)
        {
            const auto _capacity = area.height / 26 - 1;
            const auto _row = (y - area.y) / 26 - 1;
            if (_row >= 0 && _row < _capacity)
            {
                const auto _index = selected / _capacity * _capacity + _row;
                if (_index < entries.size())
                {
                    selected = _index;
                }
            }
        }

        void Emit(UI::DrawCommandBuffer& buffer, const UI::Tree& tree) const
        {
            const auto _area = tree.BoundsOf("pkgRows");
            const auto _count = _area.height / 26;
            if (_count < 1 || _area.width < 1)
            {
                return;
            }
            const auto _line = [&](si4 row, std::string label, bool active)
            {
                auto _style = tree.StyleOf(active ? "pkgAdd" : "pkgRows");
                buffer.Add({ _area.x, _area.y + row * 26, _area.width, 26 }, _style,
                           UI::Text{ std::make_shared<const UTF8Text>(std::move(label)) });
            };
            _line(0, root.empty() ? "Open a project first" :
                  std::format("{}   ({})", installed ? "In Project" : "Local Registry", entries.size()), false);
            if (_count > 1 && entries.empty())
            {
                _line(1, !error.empty() ? error : installed ? "Install from Registry" : "Add a .fscript file", false);
            }
            const size _capacity = static_cast<size>(_count - 1);
            for (size i = 0; i < _capacity && i < entries.size(); ++i)
            {
                const auto _index = selected / _capacity * _capacity + i;
                if (_index >= entries.size())
                {
                    break;
                }
                const auto _label = Path::FromNative(entries[_index]).ToUTF8();
                _line(static_cast<si4>(i + 1), std::string(_label.View()), _index == selected);
            }
        }
    };
}
