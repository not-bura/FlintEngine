#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Text.h"

#include "Layout.h"
#include "WorkspaceFile.h"
#include <stdexcept>

using namespace FlintEngine;
using namespace FlintEngine::Editor;

int main()
{
    const auto _source = LoadLayout(DefaultLayout());
    SceneSession _scene;
    Workspace _view(_source, _scene);
    const auto _find = [&](FlintStd::string_view id)
    {
        for (ui4 i = 0; i < _source->elements.size(); ++i)
        {
            if (_source->Get(_source->elements[i].id) == id)
            {
                return _view.tree.Handle({ i });
            }
        }
        throw FlintStd::runtime_error("Missing element");
    };
    _view.Arrange({ 0, 0, 1280, 800 });
    const auto _legacy = _scene.Snapshot();
    auto _live = SceneSession::Restore(_legacy);
    _view.UseSession(_live);
    _view.BeginEdit(_find("positionX"));
    _view.Input(UTF8Text("4.5"));
    _view.EndEdit(true);
    if (_live.Selected().transform.position.X != 4.5f || _scene.Snapshot() != _legacy)
    {
        return 17;
    }
    _view.Activate(_find("commandInput"));
    _view.Input(UTF8Text("add-component Health"));
    _view.SubmitCommand();
    _view.EndEdit(false);
    _view.Activate(_find("customValue"));
    _view.Input(UTF8Text("73"));
    _view.EndEdit(true);
    _view.Activate(_find("nextProperty"));
    _view.Activate(_find("customValue"));
    _view.Input(UTF8Text("1.25"));
    _view.EndEdit(true);
    const auto _saved = SceneSession::Restore(_live.Snapshot());
    if (_saved.Selected().Values().size() != 3 || _saved.Selected().Values()[0].value != 73 ||
        _saved.Selected().Values()[1].value != 1.25f)
    {
        return 19;
    }
    _view.UseSession(_scene);
    if (_scene.CanUndo() || !_live.CanUndo())
    {
        return 18;
    }
    _view.Activate(_find("addChild"));
    _view.Activate(_find("selection"));
    _view.Input(UTF8Text("子オブジェクト!"));
    _view.Backspace();
    _view.EndEdit(true);
    if (_scene.Selected().depth != 1 || _scene.Selected().name != "子オブジェクト")
    {
        return 1;
    }
    _view.BeginEdit(_find("positionX"));
    _view.Input(UTF8Text("-3.125"));
    _view.EndEdit(true);
    _view.BeginEdit(_find("positionX"));
    _view.Input(UTF8Text("NaN"));
    _view.EndEdit(true);
    if (_scene.Selected().transform.position.X != -3.125f || _scene.Cursor() != 3)
    {
        return 2;
    }
    const auto _objects = _view.tree.BoundsOf("objectList");
    _view.panels->Press(_view.tree, _objects.x + 15, _objects.y + 10, _scene);
    _view.panels->Press(_view.tree, _objects.x + 35, _objects.y + 35, _scene);
    if (_scene.Selected().id != "light")
    {
        return 13;
    }
    _view.panels->Press(_view.tree, _objects.x + 15, _objects.y + 10, _scene);
    _view.Activate(_find("duplicateObject"));
    const auto _snapshot = _scene.Snapshot();
    auto _copy = SceneSession::Restore(_snapshot);
    if (_copy.Snapshot() != _snapshot || _copy.Objects().size() != 6 || _copy.Objects()[3].depth != 1 ||
        _copy.Objects()[1].id == _copy.Objects()[3].id)
    {
        return 3;
    }
    _view.Activate(_find("deleteObject"));
    if (_scene.Objects().size() != 4)
    {
        return 4;
    }
    _view.Undo();
    if (_scene.Snapshot() != _snapshot)
    {
        return 5;
    }
    _scene.Seek(0);
    if (_scene.Snapshot() != _legacy)
    {
        return 6;
    }
    _scene.Seek(5);
    while (_scene.HasSelection())
    {
        _scene.Remove();
    }
    _view.Refresh();
    _view.Arrange({ 0, 0, 1280, 800 });
    UI::DrawCommandBuffer _buffer;
    _view.Emit(_buffer);
    if (SceneSession::Restore(_scene.Snapshot()).HasSelection() || _view.tree.BoundsOf("positionX").height)
    {
        return 7;
    }
    _view.Activate(_find("addObject"));
    if (!_scene.HasSelection() || _scene.Selected().depth != 0)
    {
        return 8;
    }
    _view.Activate(_find("filterLog"));
    if (_view.panels->Label("logCount", false) != "1 messages")
    {
        return 9;
    }
    _view.Activate(_find("clearLog"));
    if (_view.panels->Label("logCount", false) != "0 messages")
    {
        return 10;
    }
    _view.panels->Log(UTF8Text("repeat"), true);
    _view.panels->Log(UTF8Text("repeat"), true);
    _view.Activate(_find("collapseLog"));
    if (_view.panels->Label("logCount", false) != "1 messages")
    {
        return 23;
    }
    _view.Activate(_find("clearLog"));
    _view.Activate(_find("commandInput"));
    _view.Input(UTF8Text("echo hello"));
    _view.SubmitCommand();
    if (!_view.Editing() || _view.panels->Label("logCount", false) != "2 messages")
    {
        return 21;
    }
    _view.Input(UTF8Text("clear"));
    _view.RecallCommand(true);
    _view.RecallCommand(false);
    _view.SubmitCommand();
    _view.Input(UTF8Text("unknown"));
    _view.SubmitCommand();
    _view.Input(UTF8Text("clear"));
    _view.EndEdit(true);
    _view.Activate(_find("filterLog"));
    if (_view.panels->Label("logCount", false) != "1 messages")
    {
        return 22;
    }
    _view.SetProject(DefaultLayout(), false);
    _view.Refresh();
    const auto _list = _view.tree.BoundsOf("assetList");
    const auto _pressed = _view.panels->Press(_view.tree, _list.x + 6, _list.y + 6, _scene);
    const auto _folder = _view.panels->Label("projectPath", false);
    if (!_pressed || !_folder.View().ends_with("Panels"))
    {
        return 11;
    }
    _view.Activate(_find("projectUp"));
    if (_view.panels->Label("projectPath", false) != DefaultLayout().Parent().ToUTF8())
    {
        return 12;
    }
    const auto _hierarchy = _view.tree.BoundsOf("objectList");
    const auto _barAtRight = [&](const ScrollBar& bar)
    { return bar.Contains(_hierarchy.x + _hierarchy.width - 1, _hierarchy.y); };
    _view.Emit(_buffer);
    if (FlintStd::ranges::any_of(_view.scrollBars, _barAtRight))
    {
        return 14;
    }
    for (int i = 0; i < 40; ++i)
    {
        _view.Activate(_find("addObject"));
    }
    _view.Emit(_buffer);
    const auto _bar = FlintStd::ranges::find_if(_view.scrollBars, _barAtRight);
    if (_bar == _view.scrollBars.end() || !_bar->range || _bar->Row(_hierarchy.y) != 0 ||
        _bar->Row(_hierarchy.y + _hierarchy.height) != _bar->range || _bar->first != _bar->range)
    {
        return 15;
    }
    _view.panels->Scroll(_view.tree, _bar->track.x, _bar->track.y, -_bar->range, _scene);
    _view.Emit(_buffer);
    const auto _top = FlintStd::ranges::find_if(_view.scrollBars, _barAtRight);
    if (_top == _view.scrollBars.end() || _top->first || _top->thumb.y != _hierarchy.y)
    {
        return 16;
    }
    return 0;
}
