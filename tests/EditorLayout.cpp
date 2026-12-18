#include "Layout.h"
#include "WorkspaceFile.h"
#include <fstream>
#include <iterator>
#include <stdexcept>

int main()
{
    using namespace FlintEngine::UI;
    using FlintEngine::Editor::Parse;
    const auto _source = FlintEngine::Editor::LoadLayout(FlintEngine::Path::FromNative(FLINT_LAYOUT));
    FlintEngine::Editor::SceneSession _session;
    FlintEngine::Editor::Workspace _editor(_source, _session);
    auto& _workspace = _editor.tree;
    const auto _find = [&](std::string_view name)
    {
        for (ui4 i = 0; i < _source->elements.size(); ++i)
        {
            const auto& _node = _source->elements[i];
            if (_source->Get(_node.type) != "menuitem" &&
                (_source->Get(_node.id) == name || _source->Get(_node.text) == name))
            {
                return _workspace.Handle({ i });
            }
        }
        throw std::runtime_error("Missing workspace element");
    };
    const auto _bounds = [&](std::string_view name) { return _workspace.Bounds(_find(name).index); };
    _editor.Arrange({ 0, 0, 1280, 800 });
    if (!_bounds("grid").height || _bounds("game").height || _bounds("console").height ||
        _bounds("inspector").height <= _bounds("hierarchy").height)
    {
        return 8;
    }
    _editor.Activate(_find("Terminal"));
    _editor.Arrange({ 0, 0, 1280, 800 });
    if (!_bounds("shellOutput").height || _bounds("console").height || _editor.panels->Shells().Current())
    {
        return 30;
    }
    _editor.Activate(_find("Game"));
    _editor.Activate(_find("Console"));
    _editor.Arrange({ 0, 0, 960, 600 });
    if (_bounds("grid").height || !_bounds("game").height || !_bounds("console").height || _bounds("project").height)
    {
        return 9;
    }
    _editor.Activate(_find("Scene"));
    const auto _objects = _editor.tree.BoundsOf("objectList");
    _editor.panels->Press(_editor.tree, _objects.x + 8, _objects.y + 55, _session);
    _editor.Refresh();
    _editor.Arrange({ 0, 0, 1280, 800 });
    if (!_bounds("grid").height || !_bounds("console").height ||
        std::get<1>(_workspace.Resolve(_find("component"))->text)->View() != "Mesh Renderer")
    {
        return 10;
    }
    _editor.Activate(_find("positionX"));
    _editor.Activate(_find("rotationY"), true);
    _editor.Activate(_find("scaleZ"));
    _editor.panels->Press(_editor.tree, _objects.x + 8, _objects.y + 5, _session);
    _editor.Refresh();
    if (_session.Selected().transform.position.X != 0)
    {
        return 11;
    }
    _editor.Undo();
    if (_session.Selected().id != "cube" || _session.Selected().transform.scale.Z != 1)
    {
        return 12;
    }
    _editor.Redo();
    FlintEngine::Editor::Workspace _reloaded(_source, _session);
    const auto& _transform = _session.Selected().transform;
    if (_transform.position.X != 0.5f || _transform.rotation.Y != -5 || _transform.scale.Z != 1.1f)
    {
        return 13;
    }
    _reloaded.Undo();
    if (_session.Selected().transform.scale.Z != 1)
    {
        return 14;
    }
    _editor.Activate(_find("reset"));
    _editor.Redo();
    if (_session.Selected().transform.position.X != 0)
    {
        return 15;
    }
    DrawCommandBuffer _buffer;
    _editor.Emit(_buffer);
    if (_buffer.commands.empty() || _editor.ViewportBounds(_find("Scene").index, false).width != _bounds("grid").width)
    {
        return 1;
    }

    const auto _def = Parse(R"(row#root.dark.large
    div
        @ width 20px
    div
        button "Test"
            @ enabled true
            @ color #20aabb
    viewport
        @ width 40%)");
    Tree _a(_def), _b(_def);
    _a.Arrange({ 0, 0, 100, 50 });
    const auto _hit = _a.HitTest(20, 0);
    if (_hit != _a.Handle({ 3 }) || _b.Resolve(_hit) || _a.Bounds({ 2 }).width != 40 ||
        _a.HitTest(60, 49) != _a.Handle({ 4 }) || _a.Resolve(_a.HitTest(100, 0)) || _def->elements[0].classCount != 2)
    {
        return 2;
    }
    _a.Resolve(_hit)->selected = true;
    if (_b.Resolve(_b.Handle({ 3 }))->selected)
    {
        return 3;
    }
    _a.Emit(_buffer);
    if (_buffer.commands.size() != 6 || std::get<TextCommand>(_buffer.commands[4]).color.g != 170)
    {
        return 4;
    }
    _a.Arrange({ 0, 0, 10, 50 });
    if (_a.Bounds({ 1 }).width != 10 || _a.Bounds({ 2 }).width)
    {
        return 5;
    }

    {
        Tree _sample(Parse("div\n    @ background #204060"));
        _sample.Arrange({ 0, 0, 320, 200 });
        _sample.Emit(_buffer);
    }
    if (_buffer.commands.size() != 1 || std::get<DrawRectangle>(_buffer.commands.front()).bounds.width != 320)
    {
        return 6;
    }
    for (auto input : { "", "div\n  label", "div\nrow", "div\n        row", "div#a\n    div#a", "div\n    @ width -1px",
                        "label \"open", "button\n    @ enabled 1" })
    {
        try
        {
            Parse(input);
            return 7;
        }
        catch (const std::runtime_error&)
        {
            continue;
        }
    }
    _session = FlintEngine::Editor::SceneSession::Empty();
    _editor.Refresh();
    _editor.Arrange({ 0, 0, 1280, 800 });
    if (_bounds("objectList").height || _bounds("positionX").height || !_bounds("createScene").height)
    {
        return 20;
    }
    _editor.Activate(_find("createScene"));
    _editor.Arrange({ 0, 0, 1280, 800 });
    if (!_bounds("objectList").height || !_bounds("positionX").height || _bounds("createScene").height)
    {
        return 21;
    }
    const auto _headerColor = [](const FlintEngine::Color32& color)
    { return color.r == 15 && color.g == 18 && color.b == 23; };
    if (!_headerColor(_workspace.StyleOf("menubar").background) ||
        !_headerColor(_workspace.Resolve(_find("File"))->style.background))
    {
        return 22;
    }
    Tree _templates(Parse("div\n    template#item\n        @ height 19px\n    button#fill"));
    _templates.Arrange({ 0, 0, 320, 100 });
    _templates.Emit(_buffer);
    if (_templates.StyleOf("item").PixelHeight(1) != 19 || _templates.BoundsOf("fill").height != 100 ||
        _templates.HitTest(1, 1) != _templates.Handle({ 2 }) || _buffer.commands.size() != 2)
    {
        return 23;
    }
    return 0;
}
