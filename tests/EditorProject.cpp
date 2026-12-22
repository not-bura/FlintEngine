#include "Domain/Std/Errors.h"
#include "Domain/Std/Filesystem.h"
#include "Domain/Std/Streams.h"
#include "Domain/Std/Text.h"

#include "Infrastructure/IO/ProjectFiles.h"
#include "Infrastructure/IO/TextFile.h"
#include <windows.h>
#include <stdexcept>
#include <iostream>

using namespace FlintEngine;
using namespace FlintEngine::Editor;

namespace
{
    void Check(bool value, const char* message)
    {
        if (!value)
        {
            throw FlintStd::runtime_error(message);
        }
    }

    void Run(const FlintStd::filesystem::path& root)
    {
        IO::ProjectFiles _files;
        Check(IO::ProjectFiles::RecoveryDirectory() == IO::ExecutableDirectory().Join(UTF8Text("Recovery")),
              "Recovery location");
        const auto _recovery = Path::FromNative(root / "Recovery");
        const auto _first = Path::FromNative(root / L"テスト.flint");
        const auto _other = Path::FromNative(root / "Second.flint");
        SceneSession _scene;
        ProjectSession _project(_scene, _files, _recovery);
        Check(!_scene.Active() && !_project.Dirty(), "Expected Empty");
        _scene = SceneSession{};
        _scene.Select(2);
        _scene.Change({ { 7.5f, 0, 0 } });
        _project.Save(_first, true);
        Check(_scene.Selected().id == "camera" && !_project.Dirty(), "New project");
        _scene.Change({ { 6, 2, 1 } });
        _project.Open({});
        Check(_project.Count() == 2 && _project.ActiveTab() == 0 && _project.Dirty(1), "Open project tabs");
        _project.Open(_first);
        Check(_project.Count() == 2 && _scene.CanUndo() && _scene.Selected().transform.position.X == 6,
              "Reopen should select the existing tab and retain history");
        _project.Select(0);
        Check(_scene.Selected().id == "cube" && _scene.Selected().transform.position.X == 7.5f, "Draft lost");
        SceneSession _restored;
        ProjectSession _next(_restored, _files, _recovery);
        Check(_scene.Snapshot() == _restored.Snapshot(), "Restart");
        const auto _moved = root / "Moved";
        FlintStd::filesystem::create_directory(_moved);
        FlintStd::filesystem::copy(_recovery.Native(), _moved / "Recovery", FlintStd::filesystem::copy_options::recursive);
        FlintStd::filesystem::copy_file(_first.Native(), _moved / _first.Native().filename());
        SceneSession _portable;
        ProjectSession _copy(_portable, _files, Path::FromNative(_moved / "Recovery"));
        Check(_portable.Snapshot() == _scene.Snapshot(), "Moved Empty draft");
        _copy.Open(Path::FromNative(_moved / _first.Native().filename()));
        Check(_copy.Dirty() && _portable.Selected().transform.position.X == 6, "Moved project draft");
        _next.Open(_first);
        Check(_next.Dirty() && _restored.Selected().transform.position.X == 6, "Recover project");
        Check(SceneSession::Restore(_files.Read(_first)).Selected().transform.position.X == 0, "Implicit save");
        _next.Save(_first);
        Check(!_next.Dirty(), "Save");
        _restored.Create(true);
        _restored.Rename(UTF8Text("子オブジェクト"));
        _next.Checkpoint();
        _next.Open({});
        _next.Open(_first);
        Check(_restored.Selected().depth == 1 && _restored.Selected().name == "子オブジェクト", "Recover hierarchy");
        _next.Save(_first);
        Check(SceneSession::Restore(_files.Read(_first)).Snapshot() == _restored.Snapshot(), "Save hierarchy");
        _next.Open({});
        _next.Save(_other);
        _next.Open({});
        Check(!_restored.Active(), "Promoted draft still active");
        _next.Open(_other);
        Check(_restored.Selected().id == "cube", "Save As");
        _files.Write(_recovery.Join(UTF8Text("Empty.draft")), UTF8Text("broken draft"), true);
        SceneSession _clean;
        ProjectSession _fresh(_clean, _files, _recovery);
        Check(!_clean.Active() && !_files.Exists(_recovery.Join(UTF8Text("Empty.draft"))),
              "Broken draft blocked startup");
        const auto _bad = Path::FromNative(root / "Invalid.flint");
        _files.Write(_bad, UTF8Text("FlintProject 0.1.0 1 500 0"), false);
        for (auto create : { true, false })
        {
            try
            {
                if (create)
                {
                    _next.Save(_first, true);
                }
                else
                {
                    _next.Open(_bad);
                }
                throw FlintStd::logic_error("Invalid operation accepted");
            }
            catch (const FlintStd::runtime_error&)
            {
                Check(_next.File() == _other && _restored.Selected().id == "cube", "Lost active project");
            }
        }

        SceneSession _tabsScene;
        ProjectSession _tabs(_tabsScene, _files, Path::FromNative(root / "TabRecovery"));
        _tabs.Open(_first);
        Check(_tabs.Count() == 1 && _tabs.File() == _first, "Replace empty startup tab");
        _tabsScene.Rename(UTF8Text("Tab edit"));
        _tabs.Open(_other);
        Check(_tabs.Count() == 2 && _tabs.Dirty(0) && !_tabs.Dirty(), "Independent project changes");
        _tabs.Close();
        Check(_tabs.Count() == 1 && _tabs.File() == _first && _tabsScene.Selected().name == "Tab edit",
              "Close selects adjacent project");
        _tabsScene.Undo();
        Check(!_tabs.Dirty(), "Undo after switching tabs");
        _tabs.Close();
        Check(_tabs.File().Empty() && !_tabsScene.Active(), "Close last project");
    }
}

int main()
{
    const auto _root =
        FlintStd::filesystem::temp_directory_path() / FlintStd::NativeString("FlintProjectTest-" + FlintStd::to_string(GetCurrentProcessId()));
    if (!FlintStd::filesystem::create_directory(_root))
    {
        return 1;
    }
    try
    {
        Run(_root);
    }
    catch (const FlintStd::exception& error)
    {
        FlintStd::cerr << error.what() << '\n';
        return 2;
    }
    FlintStd::filesystem::remove_all(_root);
    return 0;
}
