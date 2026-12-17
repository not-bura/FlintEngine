#include "WorkspaceFile.h"
#include <stdexcept>

using namespace FlintEngine;
using namespace FlintEngine::Editor;

int main()
{
    const auto _source = LoadLayout(DefaultLayout());
    SceneSession _scene;
    Workspace _view(_source, _scene);
    const auto _find = [&](std::string_view id)
    {
        for (ui4 i = 0; i < _source->elements.size(); ++i)
        {
            if (_source->Get(_source->elements[i].id) == id)
            {
                return _view.tree.Handle({ i });
            }
        }
        throw std::runtime_error("Missing element");
    };
    _view.Arrange({ 0, 0, 1280, 800 });
    const auto _legacy = _scene.Snapshot();
    _view.Activate(_find("addChild"));
    _view.Activate(_find("selection"));
    _view.Input(Utf8Text("子オブジェクト!"));
    _view.Backspace();
    _view.EndEdit(true);
    if (_scene.Selected().depth != 1 || _scene.Selected().name != "子オブジェクト")
    {
        return 1;
    }
    _view.BeginEdit(_find("positionX"));
    _view.Input(Utf8Text("-3.125"));
    _view.EndEdit(true);
    _view.BeginEdit(_find("positionX"));
    _view.Input(Utf8Text("NaN"));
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
    if (_view.panels->Label("projectPath", false) != DefaultLayout().Parent().ToUtf8())
    {
        return 12;
    }
    return 0;
}
