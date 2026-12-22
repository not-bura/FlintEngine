#include "Domain/Std/Errors.h"
#include "Domain/Std/Text.h"
#include "Domain/Std/Values.h"

#include "Layout.h"
#include "WorkspaceFile.h"
#include <stdexcept>

using namespace FlintEngine;
using namespace FlintEngine::Editor;

int main()
{
    SceneSession _probe;
    const auto _initial = _probe.Snapshot();
    _probe.Select(1);
    const auto _selected = _probe.Snapshot();
    _probe.Rename(UTF8Text("Changed"));
    const auto _changed = _probe.Snapshot();
    _probe.Undo();
    if (_initial == _selected || _selected == _changed || _probe.CachedSnapshot() != _selected)
    {
        return 101;
    }
    _probe.Redo();
    if (_probe.CachedSnapshot() != _changed)
    {
        return 102;
    }

    auto _play = _probe.ForPlayback();
    if (_play.CanUndo() || _play.CanRedo() || _play.Snapshot() != _changed)
    {
        return 103;
    }
    _play.Remove();
    if (_probe.Snapshot() != _changed || _play.Snapshot() == _changed)
    {
        return 104;
    }

    const auto _layout = LoadLayout(DefaultLayout());
    SceneSession _session;
    Workspace _editor(_layout, _session);
    const auto _find = [&](FlintStd::string_view id)
    {
        for (ui4 i = 0; i < _layout->elements.size(); ++i)
        {
            if (_layout->Get(_layout->elements[i].id) == id)
            {
                return _editor.tree.Handle({ i });
            }
        }
        throw FlintStd::runtime_error("Missing element");
    };
    const auto _arrange = [&]() { _editor.Arrange({ 0, 0, 1280, 800 }); };
    _arrange();
    _editor.Activate(_find("history"));
    _editor.Activate(_find("positionX"));
    const auto _objects = _editor.tree.BoundsOf("objectList");
    _editor.panels->Press(_editor.tree, _objects.x + 8, _objects.y + 55, _session);
    _editor.Refresh();
    _editor.Activate(_find("rotationZ"));
    _editor.Activate(_find("reset"));
    _arrange();
    const auto _list = _editor.tree.Bounds(_find("historyList").index);
    auto& _history = _editor.history;
    const auto _seek = [&](si4 row)
    {
        const auto _hit = _history.Seek(_list.x + 10, _list.y + 24 * row + 8, _session);
        _editor.Refresh();
        _arrange();
        return _hit;
    };
    if (_session.History().size() != 3 || !_seek(0) || _session.CanUndo() || !_session.CanRedo() ||
        _session.Objects().front().transform.position.X != 0)
    {
        return 1;
    }
    if (!_seek(2) || _session.Selected().id != "cube" || _session.Selected().transform.rotation.Z != 5 ||
        _session.Objects().front().transform.position.X != 0.5f)
    {
        return 2;
    }
    UI::DrawCommandBuffer _buffer;
    _editor.Emit(_buffer);
    bool _axis = false, _reset = false;
    for (const auto& label : _buffer.labels)
    {
        if (label.text.index() == 1)
        {
            const auto _label = FlintStd::get<1>(label.text)->View();
            _axis |=
                _label.find("Rotation Z") != FlintStd::string_view::npos && _label.find("Cube") != FlintStd::string_view::npos;
            _reset |= _label.find("Reset Transform") != FlintStd::string_view::npos;
        }
    }
    if (!_axis || !_reset || !_seek(3) || _session.CanRedo() || _session.Selected().transform.rotation.Z != 0)
    {
        return 3;
    }
    _editor.Undo();
    _editor.Undo();
    _editor.Activate(_find("scaleY"));
    if (_session.Cursor() != 2 || _session.CanRedo() || _session.History().size() != 2)
    {
        return 4;
    }
    for (si4 i = 0; i < 40; ++i)
    {
        _editor.Activate(_find("positionY"));
    }
    _arrange();
    if (!_history.Scroll(_list.x + 10, _list.y + 8, -100) || !_seek(0) || _session.Cursor() != 0)
    {
        return 5;
    }
    _editor.Activate(_find("project"));
    _arrange();
    return _seek(1) ? 6 : 0;
}
