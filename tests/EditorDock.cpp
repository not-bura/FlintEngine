#include "Domain/Std/Containers.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Text.h"

#include "Layout.h"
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
    const auto _rect = [&](FlintEngine::UTF8StringView id)
    {
        for (ui4 i = 0; i < _source->elements.size(); ++i)
        {
            const auto& _node = _source->elements[i];
            if (_source->Get(_node.id) == id || (_source->Get(_node.type) == "menu" && _source->Get(_node.text) == id))
            {
                return _tree.Bounds({ i });
            }
        }
        throw FlintStd::runtime_error("Missing element");
    };
    _layout();
    const auto _scene = _rect("scene");
    const auto _left = _rect("hierarchy");
    const auto _menuHeight = _rect("menubar").height;
    if (_rect("toolbar").height != _menuHeight || _left.y - _rect("main").y != _menuHeight + 2 ||
        _scene.x - _left.x - _left.width != _rect("main").y - 2 * _menuHeight)
    {
        return 40;
    }
    DrawCommandBuffer _buffer;
    _editor.Emit(_buffer);
    const auto _menuColor = _tree.StyleOf("menubar").background;
    const auto _dockBackgroundAt = [&](si4 x, si4 y)
    {
        for (auto it = _buffer.rectangles.rbegin(); it != _buffer.rectangles.rend(); ++it)
        {
            const auto* _fill = &*it;
            const auto& _r = _fill->bounds;
            if (x >= _r.x && x < _r.x + _r.width && y >= _r.y && y < _r.y + _r.height)
            {
                const auto _c = _fill->color;
                return _c.r == _menuColor.r && _c.g == _menuColor.g && _c.b == _menuColor.b && _c.a == _menuColor.a;
            }
        }
        return false;
    };
    for (const auto& area : { _rect("projectTabs"), _rect("toolbarSpace") })
    {
        if (!_dockBackgroundAt(area.x + area.width - 4, area.y + 12))
        {
            return 42;
        }
    }
    for (const auto& panel : { _left, _scene, _rect("inspector"), _rect("project") })
    {
        if (!_dockBackgroundAt(panel.x + panel.width - 4, panel.y - 12))
        {
            return 43;
        }
    }
    if (!_dockBackgroundAt(_scene.x - 1, _scene.y + 10) || !_dockBackgroundAt(_scene.x, _rect("toolbarGap").y))
    {
        return 77;
    }
    const auto _cx = _scene.x + _scene.width / 2;
    const auto _cy = _scene.y + _scene.height / 2;
    TabMenu _context;
    _context.Open(_tree, { 0, 0, 1280, 800 }, 1260, 790,
                  { FlintEngine::UTF8Text("Hierarchy"), FlintEngine::UTF8Text("Scene") }, true);
    _context.Navigate(0, 1);
    _context.Navigate(0, 1);
    _context.Navigate(1, 0);
    _context.Navigate(0, 1);
    if (_context.Choice() != 3 || _context.submenu.x >= _context.root.x ||
        _context.submenu.y + _context.submenu.height > 800)
    {
        return 50;
    }
    _context.Open(_tree, { 0, 0, 1280, 800 }, 0, 0, { FlintEngine::UTF8Text("Scene") }, true, false, 0, 2);
    _context.Navigate(0, 1);
    _context.Navigate(0, 1);
    if (_context.Choice() != TabMenu::MOVE_RIGHT || _context.root.height != MenuBar::ITEM_HEIGHT * 3)
    {
        return 65;
    }
    _context.Open(_tree, { 0, 0, 1280, 800 }, 0, 0, {}, true, true, 2, 5);
    for (auto action :
         { 1, TabMenu::DISABLE_FOLD, TabMenu::MOVE_FIRST, TabMenu::MOVE_LEFT, TabMenu::MOVE_RIGHT, TabMenu::MOVE_LAST })
    {
        _context.Navigate(0, 1);
        if (_context.Choice() != action)
        {
            return 66;
        }
    }
    const auto _main = _rect("main");
    const auto _inspector = _rect("inspector");
    const auto _project = _rect("project");
    const auto _dividerY = _project.y - Docking::HEADER_HEIGHT - 1;
    const auto _fold = [&](si4 x, si4 y, si4 endX, si4 endY)
    {
        if (!_dock.Begin(x, y))
        {
            throw FlintStd::runtime_error("Missing divider");
        }
        _dock.Move(endX, endY);
        _dock.End(false);
        _layout();
    };
    if (!_dock.Begin(_scene.x - 1, _cy))
    {
        return 51;
    }
    _dock.Move(0, _cy);
    _layout();
    _dock.End(true);
    _layout();
    if (_rect("hierarchy").width != _left.width)
    {
        return 52;
    }
    _fold(_scene.x - 1, _cy, 0, _cy);
    if (_rect("hierarchy").width || _rect("scene").width <= _scene.width || !_dock.ExpandAt(12, _main.y + 12))
    {
        return 44;
    }
    _layout();
    if (_rect("scene").x != _scene.x)
    {
        return 45;
    }
    const auto _handleX = _scene.x - 1;
    const auto _handleY = _main.y + (_left.y + _left.height - _main.y) / 2;
    if (!_dock.HasControl(_handleX, _handleY - 8) || _dock.DismissOutside(_left.x + 10, _cy) ||
        !_dock.DismissOutside(_cx, _cy))
    {
        return 53;
    }
    _layout();
    const auto _stripX = Docking::HEADER_HEIGHT + 1;
    if (_rect("hierarchy").width || !_dock.ExpandAt(_stripX, _handleY - 8))
    {
        return 54;
    }
    _layout();
    if (!_dock.ExpandAt(_handleX, _handleY + 8) || _dock.DismissOutside(_cx, _cy) ||
        !_dock.ExpandAt(_handleX, _handleY - 8))
    {
        return 55;
    }
    _layout();
    if (_rect("hierarchy").width || !_dock.ExpandAt(12, _main.y + 12) || _dock.DismissOutside(_cx, _cy))
    {
        return 56;
    }
    _layout();
    if (!_dock.ExpandAt(_handleX, _handleY + 8) || !_dock.DismissOutside(-1, -1))
    {
        return 57;
    }
    _layout();
    const auto _folded = _dock.TabAt(12, _main.y + 12);
    if (!_dock.CanDisableFold(_folded))
    {
        return 67;
    }
    _dock.DisableFold({}, _stripX, _handleY - 8);
    _layout();
    if (_dock.CanDisableFold(_folded) || _dock.DismissOutside(-1, -1) || _rect("hierarchy").width != _left.width)
    {
        return 68;
    }
    if (_dock.HasControl(_handleX, _handleY - 8))
    {
        return 58;
    }
    _fold(_inspector.x - 1, _cy, _main.width, _cy);
    if (_rect("inspector").width || !_dock.ExpandAt(_main.width - 12, _main.y + 12))
    {
        return 46;
    }
    _layout();
    _fold(_cx, _dividerY, _cx, _main.y);
    if (_rect("scene").height || _rect("hierarchy").height || !_dock.ExpandAt(12, _main.y + 12))
    {
        return 47;
    }
    _layout();
    _fold(_cx, _dividerY, _cx, _main.y + _main.height);
    if (_rect("project").height || !_dock.ExpandAt(12, _main.y + _main.height - 12))
    {
        return 48;
    }
    _layout();
    if (_rect("project").y != _project.y || _rect("inspector").x != _inspector.x)
    {
        return 49;
    }
    _dock.Reset();
    _layout();
    const auto _sceneId = _dock.TabAt(_scene.x + 12, _scene.y - 12);
    const auto _previewID = _dock.Tabs(_sceneId).back();
    const auto _tabY = _scene.y - 12;
    for (bool active : { false, true })
    {
        for (si4 inset : { 1, 48 })
        {
            _dock.Select(active ? _previewID : _sceneId);
            _layout();
            auto _x = _scene.x;
            while (_x < _scene.x + _scene.width && _dock.TabAt(_x, _tabY) != _previewID)
            {
                ++_x;
            }
            if (!_dock.Begin(_x, _tabY) || _dock.Dragged() != _previewID)
            {
                return 90;
            }
            _dock.Move(_scene.x + _scene.width - inset, _cy);
            const auto _preview = _dock.DropPreview();
            _dock.End(false);
            _layout();
            const auto _a = _rect("scene");
            const auto _b = _rect("preview");
            if (_a.x != _scene.x || _a.width != (_scene.width - Docking::DIVIDER_WIDTH) / 2 ||
                _a.x + _a.width + Docking::DIVIDER_WIDTH != _b.x || _b.x + _b.width != _scene.x + _scene.width ||
                _a.height != _scene.height || _b.height != _scene.height || _b.y != _scene.y ||
                _preview.x != _b.x || _preview.width != _b.width || _rect("project").height != _project.height)
            {
                return 91;
            }
            _dock.Reset();
            _layout();
        }
    }
    const auto _rightArrow = _scene.x + _scene.width - 8;
    _dock.SetTitleWidth(_sceneId, _scene.width - 55);
    _layout();
    if (!_dock.ScrollButtonAt(_scene.x + 8, _tabY) || !_dock.ScrollTabs(_rightArrow, _tabY))
    {
        return 78;
    }
    _layout();
    if (_dock.TabAt(_scene.x + 32, _tabY) != _sceneId || _dock.TabAt(_rightArrow - 24, _tabY) != _previewID ||
        _dock.TabAt(_rightArrow, _tabY) != Index{} || !_rect("scene").height || !_dock.ScrollTabs(_scene.x + 8, _tabY))
    {
        return 79;
    }
    _layout();
    if (_dock.TabAt(_scene.x + 32, _tabY) != _sceneId || !_dock.Select(_previewID))
    {
        return 80;
    }
    _layout();
    if (_dock.TabAt(_rightArrow - 24, _tabY) != _previewID || !_rect("preview").height)
    {
        return 81;
    }
    _dock.SetTitleWidth(_sceneId, 35);
    _dock.Select(_sceneId);
    _layout();
    if (_dock.ScrollButtonAt(_rightArrow, _tabY))
    {
        return 82;
    }
    _context.Open(_tree, { 0, 0, 500, 110 }, 10, 10, { FlintEngine::UTF8Text("Add item") }, true, false, 0, 2,
                  FlintEngine::List<FlintEngine::UTF8Text>(10, FlintEngine::UTF8Text("Tab")));
    _context.Navigate(0, -1);
    _context.Navigate(0, -1);
    if (!_context.Listing() || _context.submenu.height != 110)
    {
        return 83;
    }
    _context.Scroll(5);
    _context.Move(_context.submenu.x + 8, _context.submenu.y + 8);
    if (_context.Choice() != 7)
    {
        return 84;
    }
    if (!_dock.Begin(_scene.x + 12, _scene.y - 12))
    {
        return 69;
    }
    _dock.Move(_scene.x + 100, _scene.y - 12);
    _dock.End(false);
    _layout();
    if (_dock.TabAt(_scene.x + 12, _scene.y - 12) != _previewID || !_rect("scene").height ||
        _dock.Tabs(_sceneId) != FlintEngine::List<Index>{ _previewID, _sceneId })
    {
        return 70;
    }
    _dock.MoveTab(_sceneId, 0);
    _layout();
    const auto _hierarchy = _dock.TabAt(_left.x + 12, _left.y - 12);
    const auto _copy = _dock.NextInstance(_hierarchy);
    _dock.AddTab(_sceneId, _copy);
    _layout();
    _editor.Emit(_buffer);
    auto& _content = _editor.ContentAt(_cx, _cy);
    if (&_content == &_editor || _content.tree.BoundsOf("hierarchy").x != _scene.x ||
        _content.tree.BoundsOf("objectList").width != _scene.width || _rect("hierarchy").width != _left.width ||
        _rect("scene").height || _dock.Tabs(_sceneId).size() != 3)
    {
        return 71;
    }
    _content.panels->Action("filterLog", _session);
    if (_content.panels->Label("filterLog", false) != "Errors" || _editor.panels->Label("filterLog", false) != "All" ||
        !_content.panels->Action("addObject", _session))
    {
        return 74;
    }
    _editor.Refresh();
    _layout();
    if (_editor.panels->Label("logCount", false) != "1 messages")
    {
        return 75;
    }
    _editor.Undo();
    _dock.MoveTab(_copy, 0);
    _layout();
    if (_dock.TabAt(_scene.x + 12, _scene.y - 12) != _copy || !_dock.Detach(_copy))
    {
        return 72;
    }
    _layout();
    if (!_rect("hierarchy").height || !_rect("scene").height || &_editor.ContentAt(_cx, _cy) != &_editor)
    {
        return 73;
    }
    _dock.Reset();
    _layout();
    const auto _historyDrag = [&](si4 x, si4 y)
    {
        const auto _tabY = _project.y - 12;
        si4 _tabX = _project.x;
        for (; _tabX < _project.x + _project.width; ++_tabX)
        {
            const auto _id = _dock.TabAt(_tabX, _tabY);
            if (_id != Index{} && _source->Get(_source->elements[_id.value].id) == "history")
            {
                break;
            }
        }
        if (!_dock.Begin(_tabX, _tabY))
        {
            throw FlintStd::runtime_error("Missing History tab");
        }
        _dock.Move(x, y);
        _dock.End(false);
        _layout();
    };
    for (si4 side = 0; side < 4; ++side)
    {
        const auto _x = side == 0 ? 3 : side == 1 ? _main.width - 3 : _cx;
        const auto _y = side == 2 ? _main.y + 3 : side == 3 ? _main.y + _main.height - 3 : _cy;
        _historyDrag(_x, _y);
        const auto _placed = _rect("history");
        if ((side < 2 && _placed.height + Docking::HEADER_HEIGHT != _main.height) ||
            (side >= 2 && _placed.width != _main.width) || (side == 0 && _placed.x != 0) ||
            (side == 1 && _placed.x + _placed.width != _main.width) ||
            (side == 2 && _placed.y != _main.y + Docking::HEADER_HEIGHT) ||
            (side == 3 && _placed.y + _placed.height != _main.y + _main.height))
        {
            return 59;
        }
        _dock.Reset();
        _layout();
    }
    // NOTE: Drag a standalone lower split past Hierarchy to the outer left edge.
    _historyDrag(_project.x + _project.width - 48, _project.y + _project.height / 2);
    const auto _bottom = _rect("history");
    if (_bottom.x <= _project.x || _bottom.y != _project.y || !_dock.Begin(_bottom.x + 12, _bottom.y - 12))
    {
        return 61;
    }
    _dock.Move(_main.x + 3, _cy);
    if (!_dock.HasDrop())
    {
        return 62;
    }
    _editor.Emit(_buffer);
    const auto _preview = _buffer.rectangles.back().bounds;
    _dock.End(false);
    _layout();
    const auto _column = _rect("history");
    if (_column.x != _main.x || _column.y != _main.y + Docking::HEADER_HEIGHT ||
        _column.height + Docking::HEADER_HEIGHT != _main.height || _column.width != _preview.width ||
        _preview.y + _preview.height != _main.y + _main.height || _rect("project").x <= _column.width)
    {
        return 63;
    }
    _dock.Reset();
    _layout();
    _historyDrag(_inspector.x - 4, _cy);
    const auto _nested = _rect("history");
    if (_nested.height + Docking::HEADER_HEIGHT != _main.height ||
        _nested.x + _nested.width + Docking::DIVIDER_WIDTH != _inspector.x || _rect("inspector").x != _inspector.x)
    {
        return 64;
    }
    _dock.Reset();
    _layout();
    _historyDrag(_left.x + 32, _cy);
    if (_rect("history").height != _left.height || _rect("history").x >= _rect("hierarchy").x)
    {
        return 60;
    }
    _dock.Reset();
    _layout();
    const auto _drag = [&](si4 x, si4 y, bool cancel = false)
    {
        if (!_dock.Begin(_left.x + 15, _left.y - 12))
        {
            throw FlintStd::runtime_error("Missing hierarchy tab");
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
    const auto _press = [&](FlintEngine::UTF8StringView name, si4 row)
    {
        const auto _header = _rect(name);
        _command = {};
        if (!_menu.Press(_tree, _header.x + 10, _header.y + 5, _command) ||
            !_menu.Press(_tree, _header.x + 10,
                         _header.y + _header.height + row * FlintEngine::Editor::MenuBar::ITEM_HEIGHT + 8, _command))
        {
            throw FlintStd::runtime_error("Menu did not consume click");
        }
        _editor.Execute(_command);
        _layout();
    };
    _editor.Execute({ Action::ShowPanel, _sceneId });
    _layout();
    if (!_rect("scene").height || _rect("hierarchy").height || _menu.Open())
    {
        return 3;
    }
    for (auto panel : _dock.AllPanels())
    {
        if (_source->Get(_source->elements[panel.value].id) == "history")
        {
            _editor.Execute({ Action::ShowPanel, panel });
        }
    }
    _layout();
    if (!_rect("historyList").height)
    {
        return 25;
    }
    _press("Window", 5);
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
         { Action::NewProject, Action::OpenProject, Action::SaveProject, Action::SaveAs, Action::ShowPanel, Action::CloseProject })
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
    FlintEngine::List<Index> _panels;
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
    const auto _tab = _dock.TabAt(_scene.x + 12, _scene.y - 14);
    if (_tab == Index{} || !_dock.Detach(_tab))
    {
        return 21;
    }
    _layout();
    if (_rect("scene").height || !_rect("preview").height)
    {
        return 22;
    }
    _editor.Execute({ Action::ShowPanel, _sceneId });
    _layout();
    if (!_rect("scene").height || _rect("preview").height)
    {
        return 23;
    }
    const auto _target = _dock.HeaderAt(_left.x + _left.width - 4, _left.y - 10);
    _dock.AddTab(_target, _tab);
    _layout();
    if (_rect("hierarchy").height || _rect("scene").x != _left.x || !_rect("preview").height)
    {
        return 41;
    }
    for (auto panel : _panels)
    {
        _dock.Detach(panel);
    }
    _layout();
    _editor.Execute({ Action::ShowPanel, _panels.front() });
    _layout();
    if (_rect("hierarchy").width != _rect("main").width)
    {
        return 24;
    }
    return 0;
}
