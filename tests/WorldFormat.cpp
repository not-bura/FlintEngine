#include "Runtime/WorldDocument.h"
#include "Application/Editor/SceneSession.h"
#include "Infrastructure/IO/ProjectFiles.h"
#include "Infrastructure/IO/TextFile.h"
#include <stdexcept>
#include <windows.h>

using namespace FlintEngine;

namespace
{
    void Check(bool passed)
    {
        if (!passed)
        {
            throw std::runtime_error("World format check failed");
        }
    }

    void Reject(const char* input)
    {
        try
        {
            Editor::SceneSession::Restore(
                UTF8Text(FlintStd::string("format = 1\nid = \"w\"\nname = \"Example\"\n") + input));
        }
        catch (const std::runtime_error&)
        {
            return;
        }
        Check(false);
    }
}

int main()
{
    auto _session = Editor::SceneSession::Restore(UTF8Text(R"(format = 1
id = "w"
name = "Earth #1" # comment
Environment:
    source = asset("sky")
    Fog:
        enabled = true
Physics3D:
    gravity = [0, -9.81, 0]
Entity "Camera":
    id = "c"
    parent = "p"
    Camera:
Entity "Player":
    id = "p"
    Health:
        points = 75
    Sound "A":
        clip = asset("a")
    Sound "B":
        clip = asset("b")
    Plugin:
        target = entity("c")
        list = [true, "a", component("p", 1)]
)"));
    Check(_session.World()->root.Text("name") == "Earth #1");
    Check(_session.World()->Component("Environment")->children.front().type == "Fog");
    const auto _settings = Runtime::WorldDocument::Parse(UTF8Text(R"(format = 1
Environment:
    Fog:
        enabled = false
        density = 0.01
)"));
    const auto _combined = _settings.children.front().WithOverrides(*_session.World()->Component("Environment"));
    Check(*_combined.children.front().Find("enabled") == "true");
    Check(*_combined.children.front().Find("density") == "0.01");
    Check(*_settings.children.front().children.front().Find("enabled") == "false");
    Check(_session.ForPlayback().World() == _session.World());
    Check(_session.Objects()[0].id == "p" && _session.Objects()[1].depth == 1);
    const auto _before = _session.Snapshot();
    _session.Select(1);
    Check(_session.Snapshot() == _before);
    _session.Select(0);
    Check(_session.SetValue({ UTF8Text("Health"), UTF8Text("points"), 90 }));
    _session.Duplicate();
    _session.Undo();
    const auto _saved = _session.Snapshot();
    Check(_saved.View().find("points = 90") != FlintStd::string_view::npos);
    Check(_saved.View().find("Sound \"B\"") != FlintStd::string_view::npos);
    Check(_saved.View().find("component(\"p\", 1)") != FlintStd::string_view::npos);
    Check(Editor::SceneSession::Restore(_saved).Snapshot() == _saved);
    Reject("Bad:\n  x = 1");
    Reject("Bad:\n    x = 1\n    x = 2");
    Reject("Entity \"X\":\n    id = \"x\"\n    parent = \"x\"");
    Reject("Entity \"X\":\n    id = \"x\"\n    parent = \"y\"");
    Reject("Entity \"X\":\n    id = \"x\"\nEntity \"Y\":\n    id = \"x\"");
    Reject("Entity \"X\":\n    id = \"x\"\n    Transform:\n        scale = [1, 2]");
    Reject("Bad:\n    x = [1,]");
    Reject("Bad:\n    x = asset(\"x\") extra");

    IO::ProjectFiles _files;
    const auto _folder =
        Path::FromNative(FlintStd::filesystem::absolute(L"WorldFormat-" + std::to_wstring(GetCurrentProcessId())));
    const auto _project = _folder.Join(UTF8Text("Test.flint"));
    const auto _startup = _files.CreateProject(_project);
    Check(IO::StartupWorld(_project) == _startup);
    Check(Editor::SceneSession::Restore(_files.Read(_startup)).Objects().empty());
    const auto _worlds = _startup.Parent();
    const auto _assets = _worlds.Parent();
    _files.Clear(_startup);
    _files.Clear(_project);
    FlintStd::filesystem::remove(_worlds.Native());
    FlintStd::filesystem::remove(_assets.Native());
    FlintStd::filesystem::remove(_folder.Native());
}
