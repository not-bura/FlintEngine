#include "WorkspaceFile.h"
#include <fstream>
#include <iterator>
#include <stdexcept>

int main()
{
    using namespace FlintEngine::UI;
    using namespace FlintEngine::Editor;
    const auto _source = FlintEngine::Editor::LoadLayout(FlintEngine::Path::FromNative(FLINT_LAYOUT));
    SceneSession _session;
    Workspace _editor(_source, _session);
    auto& _dock = _editor.docking;
    auto& _tree = _editor.tree;
    auto& _menu = _editor.menu;
    const auto _layout = [&]() { _editor.Arrange({ 0, 0, 1280, 800 }); };
    const auto _rect = [&](std::string_view id)
    {
        for (ui4 i = 0; i < _source->elements.size(); ++i)
        {
            const auto& _node = _source->elements[i];
            if (_source->Get(_node.id) == id ||
                (_source->Get(_node.type) == "menu" && _source->Get(_node.text) == id))
            {
                return _tree.Bounds({ i });
            }
        }
        throw std::runtime_error("Missing element");
    };
    _layout();
    const auto _scene = _rect("scene");
    const auto _left = _rect("hierarchy");
    const auto _cx = _scene.x + _scene.width / 2;
    const auto _cy = _scene.y + _scene.height / 2;
    const auto _drag = [&](si4 x, si4 y, bool cancel = false)
    {
        if (!_dock.Begin(_left.x + 15, _left.y - 12))
        {
            throw std::runtime_error("Missing hierarchy tab");
        }
        _dock.Move(x, y);
        _dock.End(cancel);
        _layout();
    };
    _drag(_cx, _cy, true);
    if (_rect("scene").width != _scene.width)
    {
        return 1;
    }
    _drag(_cx, _cy);
    if (_rect("scene").height || _rect("hierarchy").width <= _left.width)
    {
        return 2;
    }

    Command _command;
    const auto _press = [&](std::string_view name, si4 row)
    {
        const auto _header = _rect(name);
        _command = {};
        if (!_menu.Press(_tree, _header.x + 10, _header.y + 5, _command) ||
            !_menu.Press(_tree, _header.x + 10,
                         _header.y + _header.height + row * FlintEngine::Editor::MenuBar::ItemHeight + 8, _command))
        {
            throw std::runtime_error("Menu did not consume click");
        }
        _editor.Execute(_command);
        _layout();
    };
    _press("Window", 1);
    if (!_rect("scene").height || _rect("hierarchy").height || _menu.Open())
    {
        return 3;
    }
    _press("Window", 6);
    if (!_rect("historyList").height)
    {
        return 25;
    }
    _press("Window", 7);
    if (_rect("hierarchy").width != _left.width)
    {
        return 4;
    }
    for (si4 side = 0; side < 4; ++side)
    {
        const auto _x = side == 0 ? _scene.x + 2 : side == 1 ? _scene.x + _scene.width - 2 : _cx;
        const auto _y = side == 2 ? _scene.y + 2 : side == 3 ? _scene.y + _scene.height - 2 : _cy;
        _drag(_x, _y);
        const auto _a = _rect("hierarchy");
        const auto _b = _rect("scene");
        if (!_a.height || !_b.height || (side == 0 && _a.x >= _b.x) || (side == 1 && _a.x <= _b.x) ||
            (side == 2 && _a.y >= _b.y) || (side == 3 && _a.y <= _b.y))
        {
            return 5;
        }
        _dock.Reset();
        _layout();
    }
    if (!_dock.Begin(_scene.x - 2, _cy))
    {
        return 6;
    }
    _dock.Move(_scene.x + 50, _cy);
    _layout();
    if (_rect("hierarchy").width <= _left.width)
    {
        return 7;
    }
    _dock.End(true);
    _layout();
    if (_rect("hierarchy").width != _left.width)
    {
        return 8;
    }
    _press("Edit", 0);
    if (!_menu.Open() || _command.action != Action::None)
    {
        return 9;
    }
    _menu.Close(_tree);
    _press("Edit", 2);
    _press("Edit", 0);
    if (!_session.CanRedo() || _menu.Open())
    {
        return 10;
    }
    _press("Edit", 1);
    if (!_session.CanUndo())
    {
        return 11;
    }
    si4 _row = 0;
    for (auto action :
         { Action::NewProject, Action::OpenProject, Action::SaveProject, Action::SaveAs, Action::CloseProject })
    {
        _press("File", _row++);
        if (_command.action != action)
        {
            return 20;
        }
    }
    _press("File", _row);
    if (_command.action != Action::Reload)
    {
        return 12;
    }
    _menu.Navigate(_tree, 0, 1);
    _menu.Navigate(_tree, 1, 0);
    _menu.Navigate(_tree, 0, 1);
    if (_menu.Accept(_tree).action != Action::ResetTransform || _menu.Open())
    {
        return 13;
    }
    std::vector<Index> _panels;
    for (ui4 i = 0; i < _source->elements.size(); ++i)
    {
        const auto& _element = _source->elements[i];
        if (_source->Get(_element.type) == "panel")
        {
            _panels.push_back({ i });
        }
    }
    for (auto panel : _panels)
    {
        if (!_dock.Detach(panel) || _dock.Detach(panel))
        {
            return 14;
        }
        _layout();
        if (_tree.Bounds(panel).width || _dock.Select(panel))
        {
            return 15;
        }
    }
    if (!_dock.BeginReturn(_panels.front()))
    {
        return 16;
    }
    _dock.Move(_cx, _cy);
    if (!_dock.HasDrop())
    {
        return 17;
    }
    _dock.End(false);
    _layout();
    if (_tree.Bounds(_panels.front()).width != _rect("main").width)
    {
        return 18;
    }
    for (auto panel : _panels)
    {
        _dock.Restore(panel);
    }
    _layout();
    if (_rect("hierarchy").width != _left.width || !_rect("inspector").height)
    {
        return 19;
    }
    const auto _closeX = _scene.x + 99;
    const auto _closeY = _scene.y - 14;
    const auto _tab = _dock.CloseAt(_closeX, _closeY);
    if (_tab == Index{} || _dock.Begin(_closeX, _closeY) || !_dock.Detach(_tab))
    {
        return 21;
    }
    _layout();
    if (_rect("scene").height || !_rect("game").height)
    {
        return 22;
    }
    _press("Window", 1);
    if (!_rect("scene").height || _rect("game").height)
    {
        return 23;
    }
    for (auto panel : _panels)
    {
        _dock.Detach(panel);
    }
    _layout();
    _press("Window", 0);
    if (_rect("hierarchy").width != _rect("main").width)
    {
        return 24;
    }
    return 0;
}
