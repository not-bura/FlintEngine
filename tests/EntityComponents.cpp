#include "Domain/Std/Errors.h"
#include "Domain/Std/Math.h"

#include "Application/Editor/SceneSession.h"
#include "Domain/Scene/WorldTransforms.h"
#include <cmath>
#include <stdexcept>

using namespace FlintEngine;
using namespace FlintEngine::Editor;

int main()
{
    SceneSession _scene;
    const auto _original = _scene.Snapshot();
    if (!_original.View().starts_with("FlintProject 0.1.0 ") ||
        SceneSession::Restore(SceneSession::Empty().Snapshot()).Active())
    {
        return 15;
    }
    for (auto _old : { "FlintProject 2 1 0 0\n", "FlintProject 3 1 0 0\n" })
    {
        try
        {
            SceneSession::Restore(UTF8Text(_old));
            return 16;
        }
        catch (const FlintStd::runtime_error&)
        {
        }
    }
    _scene.Create();
    const auto _parent = _scene.Selected().id;
    _scene.Change({ { 4, 5, 0 }, { 0, 0, 90 }, { 2, 3, 1 } });
    _scene.Create(true);
    const auto _child = _scene.Selected().id;
    _scene.Change({ { 1, 0, 0 } });
    const UTF8Text _circle("Circle");
    const UTF8Text _tag("Player Tag");
    if (!_scene.SetComponent(_circle, true) || !_scene.SetComponent(_tag, true) ||
        _scene.SetComponent(_circle, true) || _scene.SetComponent(UTF8Text("Transform"), false))
    {
        return 1;
    }
    const auto _saved = _scene.Snapshot();
    auto _playback = _scene.ForPlayback();
    if (&_playback.Objects() != &_scene.Objects())
    {
        return 13;
    }
    _playback.SetComponent(_circle, false);
    if (&_playback.Objects() == &_scene.Objects() || !_scene.Selected().Has("Circle") ||
        _playback.Selected().Has("Circle") || _scene.Snapshot() != _saved)
    {
        return 14;
    }
    auto _restored = SceneSession::Restore(_saved);
    if (!_saved.View().starts_with("FlintProject 0.1.0 ") || _restored.Snapshot() != _saved ||
        !_restored.Selected().Has("Player Tag") || !_restored.Selected().Has("Circle"))
    {
        return 2;
    }
    _scene.SetComponent(_circle, false);
    if (_scene.Selected().Has("Circle") || !_scene.Selected().Has("Player Tag"))
    {
        return 3;
    }
    _scene.Undo();
    if (_scene.Snapshot() != _saved)
    {
        return 4;
    }
    _scene.Redo();
    _scene.Undo();
    Runtime::WorldTransforms _world;
    if (_world.Update(_scene.Objects()) != 5 || _world.Update(_scene.Objects()) != 0 ||
        _world.Parent(4) != 3 || FlintStd::abs(_world.World(4).values[13] - 7) > 0.001f)
    {
        return 5;
    }
    if (!_scene.Select(_parent))
    {
        return 6;
    }
    _scene.Change({ { 3, 0, 0 } });
    if (_world.Update(_scene.Objects()) != 2 || _world.Changed(2) || _world.World(4).values[12] != 4)
    {
        return 7;
    }
    _scene.Duplicate();
    if (_scene.Selected().id == _parent || _scene.Objects().back().id == _child ||
        !_scene.Objects().back().Has("Player Tag"))
    {
        return 8;
    }
    _scene.Select(_parent);
    _scene.Remove();
    if (_scene.Select(_child))
    {
        return 9;
    }
    _scene.Undo();
    if (!_scene.Select(_child))
    {
        return 10;
    }
    _scene.Seek(0);
    if (_scene.Snapshot() != _original)
    {
        return 11;
    }
    auto _unknown = SceneSession::Restore(UTF8Text("FlintProject 0.1.0 1 0 1\na a Mod 0 0 1 Mod hp 33 0 0 0 0 0 0 1 1 1\n"));
    const auto _stored = _unknown.Snapshot();
    _unknown.SetComponent(UTF8Text("Mod"), false);
    if (!_unknown.Selected().Values().empty())
    {
        return 13;
    }
    _unknown.Undo();
    if (_unknown.Snapshot() != _stored || _unknown.Selected().Values().front().value != 33)
    {
        return 14;
    }
    try
    {
        SceneSession::Restore(UTF8Text("FlintProject 0.1.0 1 0 1\na a Mod 0 0 2 Mod hp 1 Mod hp 2 0 0 0 0 0 0 1 1 1\n"));
        return 15;
    }
    catch (const FlintStd::runtime_error&)
    {
    }
    try
    {
        SceneSession::Restore(UTF8Text("FlintProject 0.1.0 1 0 1\na a Circle 0 1 Circle 0 0 0 0 0 0 0 1 1 1\n"));
        return 12;
    }
    catch (const FlintStd::runtime_error&)
    {
        return 0;
    }
}
