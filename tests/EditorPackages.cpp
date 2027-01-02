#include "Domain/Std/Errors.h"
#include "Domain/Std/Filesystem.h"
#include "Domain/Std/Streams.h"
#include "Domain/Std/Text.h"

#include "PackageRemoval.h"
#include <fstream>
#include <iostream>
#include <windows.h>

namespace
{
    namespace fs = FlintStd::filesystem;
    using FlintEngine::Editor::PackageStore;

    void Check(bool value)
    {
        if (!value)
        {
            throw FlintStd::runtime_error("Package assertion failed");
        }
    }

    void Run(const fs::path& base)
    {
        PackageStore _store;
        _store.registry = base / "registry";
        _store.root = base / "project" / "Packages";
        const auto _add = [&](const char* id, const char* version, const char* dependencies)
        {
            const auto _dir = base / id / version;
            fs::create_directories(_dir / "Runtime");
            FlintStd::ofstream(_dir / "Runtime/Tool.fscript") << "export fn Tool(n: float) -> float { return n; }";
            FlintStd::ofstream(_dir / "Runtime/Data.txt") << "resource";
            FlintStd::ofstream(_dir / "tool.fpackage") << "{\"name\":\"" << id << "\",\"version\":\"" << version
                << "\",\"dependencies\":{" << dependencies << "}}";
            _store.Import(_dir / "tool.fpackage");
        };
        _add("core", "1.2.0", "");
        _add("feature", "1.0.0", R"("core":"1.2.0")");
        _add("core", "1.10.0", "");
        _add("feature", "2.0.0", R"("core":"1.10.0")");
        _add("broken", "1.0.0", R"("missing":"1.0.0")");
        _add("cycle", "1.0.0", R"("cycle":"1.0.0")");
        Check(!_store.blocked && _store.catalog.size() == 6 && _store.Find("core")->version == "1.10.0");
        _store.Change(*_store.Find("feature", "1.0.0"), false);
        Check(_store.direct.size() == 1 && _store.resolved.at("core") == "1.2.0");
        const auto _cache = _store.root / "Cache/core@1.2.0";
        Check(fs::exists(_cache / "tool.fpackage"));
        Check(fs::exists(_cache / "Runtime/Tool.fscript"));
        Check(PackageStore::Read(_cache / "Runtime/Data.txt") == "resource");
        const auto _manifest = _store.root / "manifest.json";
        const auto _before = PackageStore::Read(_manifest);
        for (const auto* id : { "cycle", "broken", "core" })
        {
            bool _failed = false;
            try
            {
                _store.Change(*_store.Find(id), false);
            }
            catch (const FlintStd::runtime_error&)
            {
                _failed = true;
            }
            Check(_failed && PackageStore::Read(_manifest) == _before);
        }
        _store.Change(*_store.Find("feature"), false);
        Check(_store.resolved.at("core") == "1.10.0");
        _store.Change(*_store.Find("feature", "1.0.0"), false);
        Check(PackageStore::Read(_manifest) == _before);
        using FlintEngine::Editor::PackageRemoval;
        const FlintEngine::UI::Rect _area{ 20, 40, 640, 400 };
        const auto _layout = PackageRemoval::Arrange(_area);
        const PackageRemoval _request{ HWND_MESSAGE, _store.root, "feature", "1.0.0" };
        auto _dialog = _request;
        FlintEngine::UTF8String _status;
        FlintEngine::UI::DrawCommandBuffer _buffer;
        _dialog.Emit(_buffer, _area);
        Check(_buffer.Count() != 0);
        _dialog.Handle(_store, _area, WM_LBUTTONDOWN, 0, 21, 41, _status);
        Check(_dialog.owner && PackageStore::Read(_manifest) == _before);
        _dialog.Handle(_store, _area, WM_KEYDOWN, VK_RETURN, 0, 0, _status);
        Check(!_dialog.owner && PackageStore::Read(_manifest) == _before);
        _dialog = _request;
        _dialog.Handle(_store, _area, WM_KEYDOWN, VK_TAB, 0, 0, _status);
        _dialog.Handle(_store, _area, WM_KEYDOWN, VK_ESCAPE, 0, 0, _status);
        Check(!_dialog.owner && PackageStore::Read(_manifest) == _before);
        _dialog = _request;
        _dialog.Handle(_store, _area, WM_LBUTTONDOWN, 0, _layout.cancel.x, _layout.cancel.y, _status);
        Check(!_dialog.owner && PackageStore::Read(_manifest) == _before);
        _dialog = _request;
        _dialog.version = "2.0.0";
        _dialog.Handle(_store, _area, WM_LBUTTONDOWN, 0, _layout.remove.x, _layout.remove.y, _status);
        Check(!_dialog.owner && PackageStore::Read(_manifest) == _before);
        _dialog = _request;
        _dialog.Handle(_store, _area, WM_LBUTTONDOWN, 0, _layout.remove.x, _layout.remove.y, _status);
        Check(_store.resolved.empty() && _store.direct.empty());
        const auto _unsupported = base / "unsupported";
        fs::create_directories(_unsupported);
        for (const auto* name : { "old.fscript", "package.json", "archive.zip" })
        {
            const auto _file = _unsupported / name;
            FlintStd::ofstream(_file) << R"({"name":"unsupported","version":"1.0.0"})";
            bool _rejected = false;
            try
            {
                _store.Import(_file);
            }
            catch (const FlintStd::runtime_error&)
            {
                _rejected = true;
            }
            Check(_rejected && !_store.Find("unsupported"));
        }
        _store.bundled = fs::path(__FILE__).parent_path().parent_path() / "assets/packages";
        _store.Load();
        const auto* _easing = _store.Find("com.flint.easing", "1.0.0");
        Check(_easing && _easing->source.filename() == L"Easing.fpackage");
        _store.Change(*_easing, false);
        Check(fs::exists(_store.root / "Cache/com.flint.easing@1.0.0/Samples~/Fade.fscript"));
        FlintStd::ofstream(_manifest) << "invalid";
        _store.Load();
        Check(_store.blocked && PackageStore::Read(_manifest) == "invalid");
    }
}

int main()
{
    const auto _base = fs::temp_directory_path() / FlintStd::NativeString("flint-packages-" + FlintStd::to_string(GetCurrentProcessId()));
    if (!fs::create_directory(_base))
    {
        return 2;
    }
    try
    {
        Run(_base);
        fs::remove_all(_base);
        return 0;
    }
    catch (const FlintStd::exception& error)
    {
        FlintStd::cerr << error.what() << '\n';
        return 1;
    }
    catch (...)
    {
        return 3;
    }
}
