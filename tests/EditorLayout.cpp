#include "Layout.h"
#include <fstream>
#include <iterator>
#include <stdexcept>

int main()
{
    using namespace FlintEngine::UI;
    using FlintEngine::Editor::Parse;
    std::ifstream _file(FLINT_LAYOUT);
    const auto _source = Parse(std::string(std::istreambuf_iterator<char>{ _file }, {}));
    FlintEngine::Editor::SceneSession _session;
    FlintEngine::Editor::Workspace _editor(_source, _session);
    auto& _workspace = _editor.m_tree;
    const auto _find = [&](std::string_view name)
    {
        for (ui4 i = 0; i < _source->m_elements.size(); ++i)
        {
            const auto& _node = _source->m_elements[i];
            if (_source->Get(_node.m_type) != "menuitem" &&
                (_source->Get(_node.m_id) == name || _source->Get(_node.m_text) == name))
            {
                return _workspace.Handle({ i });
            }
        }
        throw std::runtime_error("Missing workspace element");
    };
    const auto _bounds = [&](std::string_view name) { return _workspace.Bounds(_find(name).m_index); };
    _editor.Arrange({ 0, 0, 1280, 800 });
    if (!_bounds("grid").m_height || _bounds("game").m_height || _bounds("console").m_height ||
        _bounds("inspector").m_height <= _bounds("hierarchy").m_height)
    {
        return 8;
    }
    _editor.Activate(_find("Game"));
    _editor.Activate(_find("Console"));
    _editor.Arrange({ 0, 0, 960, 600 });
    if (_bounds("grid").m_height || !_bounds("game").m_height || !_bounds("console").m_height ||
        _bounds("project").m_height)
    {
        return 9;
    }
    _editor.Activate(_find("Scene"));
    _editor.Activate(_find("cube"));
    _editor.Arrange({ 0, 0, 1280, 800 });
    if (!_bounds("grid").m_height || !_bounds("console").m_height ||
        *std::get<1>(_workspace.Resolve(_find("component"))->m_text) != "Mesh Renderer")
    {
        return 10;
    }
    _editor.Activate(_find("positionX"));
    _editor.Activate(_find("rotationY"), true);
    _editor.Activate(_find("scaleZ"));
    _editor.Activate(_find("camera"));
    if (_session.Selected().m_transform.m_position.X != 0)
    {
        return 11;
    }
    _editor.Undo();
    if (_session.Selected().m_id != "cube" || _session.Selected().m_transform.m_scale.Z != 1)
    {
        return 12;
    }
    _editor.Redo();
    FlintEngine::Editor::Workspace _reloaded(_source, _session);
    const auto& _transform = _session.Selected().m_transform;
    if (_transform.m_position.X != 0.5f || _transform.m_rotation.Y != -5 || _transform.m_scale.Z != 1.1f)
    {
        return 13;
    }
    _reloaded.Undo();
    if (_session.Selected().m_transform.m_scale.Z != 1)
    {
        return 14;
    }
    _editor.Activate(_find("reset"));
    _editor.Redo();
    if (_session.Selected().m_transform.m_position.X != 0)
    {
        return 15;
    }
    DrawCommandBuffer _buffer;
    _editor.Emit(_buffer);
    if (_buffer.m_commands.empty() || std::get<DrawRectangle>(_buffer.m_commands.back()).m_bounds.m_x !=
                                          _bounds("grid").m_x + _bounds("grid").m_width / 2 - 1)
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
    if (_hit != _a.Handle({ 3 }) || _b.Resolve(_hit) || _a.Bounds({ 2 }).m_width != 40 ||
        _a.HitTest(60, 49) != _a.Handle({ 4 }) || _a.Resolve(_a.HitTest(100, 0)) ||
        _def->m_elements[0].m_classCount != 2)
    {
        return 2;
    }
    _a.Resolve(_hit)->m_selected = true;
    if (_b.Resolve(_b.Handle({ 3 }))->m_selected)
    {
        return 3;
    }
    _a.Emit(_buffer);
    if (_buffer.m_commands.size() != 6 || std::get<TextCommand>(_buffer.m_commands[4]).m_color.m_g != 170)
    {
        return 4;
    }
    _a.Arrange({ 0, 0, 10, 50 });
    if (_a.Bounds({ 1 }).m_width != 10 || _a.Bounds({ 2 }).m_width)
    {
        return 5;
    }

    {
        Tree _sample(Parse("div\n    @ background #204060"));
        _sample.Arrange({ 0, 0, 320, 200 });
        _sample.Emit(_buffer);
    }
    if (_buffer.m_commands.size() != 1 || std::get<DrawRectangle>(_buffer.m_commands.front()).m_bounds.m_width != 320)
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
    return 0;
}
