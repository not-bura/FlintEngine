#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Text.h"
#include "Domain/Std/Values.h"

#include "Layout.h"
#include "WorkspaceFile.h"
#include <fstream>
#include <iterator>
#include <stdexcept>

int main()
{
    using namespace FlintEngine::UI;
    using FlintEngine::Editor::Parse;
    Tree _styled(Parse("div\n    button#ok.primary\n    button#cancel.primary\n        @ height 12px",
        "#ok { height: 32px } .primary { height: 24px; width: 40px; } "
        "button { height: 8px; width: 10px } .primary { width: 48px }"));
    if (_styled.StyleOf("ok").PixelHeight(0) != 32 || _styled.StyleOf("cancel").PixelHeight(0) != 12 ||
        _styled.StyleOf("ok").PixelWidth(0) != 48)
    {
        throw FlintStd::runtime_error("Style precedence");
    }
    for (const auto* sheet : { "div { border-radius: -1px }", "div { border-radius: 10% }",
                             "div { box-shadow: 0px 2px -4px #101010 }", "div { box-shadow: 1px 2px }",
                             "div { command: bad }", "#x { width: 101% }", ".invalid { color: #ffffff;" })
    {
        try
        {
            Parse("div", sheet);
        }
        catch (const FlintStd::runtime_error&)
        {
            continue;
        }
        throw FlintStd::runtime_error("Accepted invalid style");
    }
    Tree _rounded(Parse("div\n    button#round.primary \"OK\"\n        @ border-radius 8px\n    template#row.primary",
        ".primary { border-radius: 4px }"));
    _rounded.Arrange({ 0, 0, 100, 24 });
    DrawCommandBuffer _paint, _extra;
    _rounded.Emit(_paint);
    _extra.Add({ 0, 24, 100, 24 }, _rounded.StyleOf("row"), StringId{ 1 });
    _paint.Append(FlintStd::move(_extra));
    if (_paint.rectangles.size() != 3 || _paint.corners.size() != 2 || _paint.corners[0].index != 1 ||
        _paint.corners[0].radius != 8 || _paint.corners[1].index != 2 || _paint.corners[1].radius != 4 ||
        _paint.labels.size() != 2 || _paint.labels[0].before != 2 || _paint.labels[1].before != 3 ||
        _rounded.HitTest(0, 0) != _rounded.Handle({ 0 }) || _rounded.HitTest(10, 10) != _rounded.Handle({ 1 }))
    {
        throw FlintStd::runtime_error("Rounded controls");
    }
    _paint.Clear();
    if (_paint.Count() || !_paint.corners.empty() || !_paint.labelOptions.empty())
    {
        throw FlintStd::runtime_error("Stale paint data");
    }
    Tree _effects(Parse("row\n    button#plain\n        @ box-shadow none\n    button#raised\n"
                        "        @ box-shadow -2px 3px 0px #10203080", "button { box-shadow: 1px 2px 4px #303030; }"));
    _effects.Arrange({ 0, 0, 200, 50 });
    _effects.Emit(_extra);
    _paint.Add({ 0, 0, 10, 10 }, Style{});
    _paint.Append(FlintStd::move(_extra));
    if (_paint.shadows.size() != 1 || _paint.shadows.front().index != 3 ||
        _paint.shadows.front().shadow.x != -2 || _paint.shadows.front().shadow.color.a != 128 ||
        _effects.StyleOf("plain").shadow || !_extra.shadows.empty())
    {
        throw FlintStd::runtime_error("Shadow precedence or indexing");
    }
    const auto _source = FlintEngine::Editor::LoadLayout(FlintEngine::Path::FromNative(FLINT_LAYOUT));
    FlintEngine::Editor::SceneSession _session;
    FlintEngine::Editor::Workspace _editor(_source, _session);
    auto& _workspace = _editor.tree;
    const auto _find = [&](FlintEngine::UTF8StringView name)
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
        throw FlintStd::runtime_error("Missing workspace element");
    };
    const auto _bounds = [&](FlintEngine::UTF8StringView name) { return _workspace.Bounds(_find(name).index); };
    _editor.Arrange({ 0, 0, 1280, 800 });
    if (!_bounds("grid").height || _bounds("preview").height || _bounds("console").height ||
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
    _editor.Activate(_find("Preview"));
    _editor.Activate(_find("Console"));
    _editor.Arrange({ 0, 0, 960, 600 });
    if (_bounds("grid").height || !_bounds("preview").height || !_bounds("console").height || _bounds("project").height)
    {
        return 9;
    }
    _editor.Activate(_find("Scene"));
    const auto _objects = _editor.tree.BoundsOf("objectList");
    _editor.panels->Press(_editor.tree, _objects.x + 8, _objects.y + 55, _session);
    _editor.Refresh();
    _editor.Arrange({ 0, 0, 1280, 800 });
    if (!_bounds("grid").height || !_bounds("console").height ||
        FlintStd::get<1>(_workspace.Resolve(_find("component"))->text)->View() != "Mesh Renderer")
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
    if (!_buffer.Count() || _editor.ViewportBounds(_find("Scene").index, false).width != _bounds("grid").width)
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
    if (_buffer.Count() != 6 || _buffer.labels.at(0).before != 4 || _buffer.labels.at(0).color.g != 170)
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
    if (_buffer.Count() != 1 || _buffer.rectangles.front().bounds.width != 320)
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
        catch (const FlintStd::runtime_error&)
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
        _templates.HitTest(1, 1) != _templates.Handle({ 2 }) || _buffer.Count() != 2)
    {
        return 23;
    }
    return 0;
}
