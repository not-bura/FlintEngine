#include "Layout.h"
#include <fstream>
#include <iterator>
#include <stdexcept>

int main()
{
    using namespace FlintEngine::UI;
    using namespace FlintEngine::Editor;
    std::ifstream _file(FLINT_LAYOUT);
    auto _source = Parse(std::string(std::istreambuf_iterator<char>{ _file }, {}));
    SceneSession _session;
    Workspace _editor(_source, _session);
    auto& _dock = _editor.m_docking;
    auto& _tree = _editor.m_tree;
    auto& _menu = _editor.m_menu;
    const auto _layout = [&]() { _editor.Arrange({ 0, 0, 1280, 800 }); };
    const auto _rect = [&](std::string_view id)
    {
        for (ui4 i = 0; i < _source->m_elements.size(); ++i)
        {
            const auto& _node = _source->m_elements[i];
            if (_source->Get(_node.m_id) == id ||
                (_source->Get(_node.m_type) == "menu" && _source->Get(_node.m_text) == id))
            {
                return _tree.Bounds({ i });
            }
        }
        throw std::runtime_error("Missing element");
    };
    _layout();
    const auto _scene = _rect("scene");
    const auto _left = _rect("hierarchy");
    const auto _cx = _scene.m_x + _scene.m_width / 2;
    const auto _cy = _scene.m_y + _scene.m_height / 2;
    const auto _drag = [&](si4 x, si4 y, bool cancel = false)
    {
        if (!_dock.Begin(_left.m_x + 15, _left.m_y - 12))
        {
            throw std::runtime_error("Missing hierarchy tab");
        }
        _dock.Move(x, y);
        _dock.End(cancel);
        _layout();
    };
    _drag(_cx, _cy, true);
    if (_rect("scene").m_width != _scene.m_width)
    {
        return 1;
    }
    _drag(_cx, _cy);
    if (_rect("scene").m_height || _rect("hierarchy").m_width <= _left.m_width)
    {
        return 2;
    }

    Command _command;
    const auto _press = [&](std::string_view name, si4 row)
    {
        const auto _header = _rect(name);
        _command = {};
        if (!_menu.Press(_tree, _header.m_x + 10, _header.m_y + 5, _command) ||
            !_menu.Press(_tree, _header.m_x + 10, _header.m_y + _header.m_height + row * 28 + 8, _command))
        {
            throw std::runtime_error("Menu did not consume click");
        }
        _editor.Execute(_command);
        _layout();
    };
    _press("Window", 1);
    if (!_rect("scene").m_height || _rect("hierarchy").m_height || _menu.Open())
    {
        return 3;
    }
    _press("Window", 6);
    if (_rect("hierarchy").m_width != _left.m_width)
    {
        return 4;
    }
    for (si4 side = 0; side < 4; ++side)
    {
        const auto _x = side == 0 ? _scene.m_x + 2 : side == 1 ? _scene.m_x + _scene.m_width - 2 : _cx;
        const auto _y = side == 2 ? _scene.m_y + 2 : side == 3 ? _scene.m_y + _scene.m_height - 2 : _cy;
        _drag(_x, _y);
        const auto _a = _rect("hierarchy");
        const auto _b = _rect("scene");
        if (!_a.m_height || !_b.m_height || (side == 0 && _a.m_x >= _b.m_x) || (side == 1 && _a.m_x <= _b.m_x) ||
            (side == 2 && _a.m_y >= _b.m_y) || (side == 3 && _a.m_y <= _b.m_y))
        {
            return 5;
        }
        _dock.Reset();
        _layout();
    }
    if (!_dock.Begin(_scene.m_x - 2, _cy))
    {
        return 6;
    }
    _dock.Move(_scene.m_x + 50, _cy);
    _layout();
    if (_rect("hierarchy").m_width <= _left.m_width)
    {
        return 7;
    }
    _dock.End(true);
    _layout();
    if (_rect("hierarchy").m_width != _left.m_width)
    {
        return 8;
    }
    _press("Edit", 0);
    if (!_menu.Open() || _command.m_action != Action::None)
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
    _press("File", 0);
    if (_command.m_action != Action::Reload)
    {
        return 12;
    }
    _menu.Navigate(_tree, 0, 1);
    _menu.Navigate(_tree, 1, 0);
    _menu.Navigate(_tree, 0, 1);
    if (_menu.Accept(_tree).m_action != Action::ResetTransform || _menu.Open())
    {
        return 13;
    }
    std::vector<Index> _panels;
    for (ui4 i = 0; i < _source->m_elements.size(); ++i)
    {
        const auto& _element = _source->m_elements[i];
        if (_source->Get(_element.m_type) == "panel")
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
        if (_tree.Bounds(panel).m_width || _dock.Select(panel))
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
    if (_tree.Bounds(_panels.front()).m_width != _rect("main").m_width)
    {
        return 18;
    }
    for (auto panel : _panels)
    {
        _dock.Restore(panel);
    }
    _layout();
    if (_rect("hierarchy").m_width != _left.m_width || !_rect("inspector").m_height)
    {
        return 19;
    }
    return 0;
}
