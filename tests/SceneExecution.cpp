#include "Domain/Std/Core.h"
#include "Domain/Std/Math.h"
#include "Domain/Std/Streams.h"
#include "Domain/Std/Text.h"

#include "Presentation/Scene/SceneView.h"
#include "Infrastructure/IO/TextFile.h"
#include <cmath>
#include <fstream>
#include <iterator>

using namespace FlintEngine;

int main()
{
    Runtime::SceneObjects _source({ { UTF8Text("target"), UTF8Text("Target"), UTF8Text("Cube"), {} },
                                    { UTF8Text("script"), UTF8Text("Logic"), UTF8Text("Script Cube"), {} } });
    _source.Write()[0].transform.rotation.Y = 10;
    const auto _root = IO::ExecutableDirectory();
    Runtime::SceneProgram _program(_source, _root.Join(UTF8Text("Scenes")));
    FlintStd::ifstream _file(_root.Native() / "Scenes" / "Cube.fassembly", FlintStd::ios::binary);
    const Runtime::SceneProgram _embedded(Script::Assembly::FromBytes(
        UTF8String(FlintStd::istreambuf_iterator<char>(_file), FlintStd::istreambuf_iterator<char>())));
    const auto _update = _embedded.BindContext("UpdateEntity");
    const auto _key = _program.BindContext("OnKey");
    if (!_update || !_key)
    {
        return 1;
    }
    Presentation::SceneView _view{ _source };
    _view.Sync(_embedded);
    _view.Animate(_update, 1, 0.01f, {});
    if (FlintStd::abs(_view.Pose(0).rotation.Y - 67.29578f) > 0.001f || _view.Pose(1).rotation.Y != 0 ||
        _source.Read()[0].transform.rotation.Y != 10)
    {
        return 2;
    }
    _view.Sync(_program);
    if (_view.Pose(0).rotation.Y != 10)
    {
        return 3;
    }
    sf4 _state[]{ 1, 0, 0, 1, 0 };
    _key('M', { _state, _state });
    _key('T', { _state, _state });
    if (_state[3] != 0 || _state[4] != 1)
    {
        return 4;
    }
    auto& _data = _source.Write();
    _data[0].SetData({ { UTF8Text("Motion") }, { { UTF8Text("Motion"), UTF8Text("speed"), 2.f } } });
    _data[1].component = UTF8Text("Script Motion");
    Runtime::SceneProgram _motion(_source, _root.Join(UTF8Text("Scenes")));
    const auto _tick = _motion.BindContext("UpdateEntity");
    _view.Sync(_motion);
    ui1 _keys[256]{};
    _keys['D'] = _keys[16] = 1;
    _view.Animate(_tick, 0.5f, 0.5f, _keys);
    const auto* _first = _view.Objects()[0].extra.get();
    _view.Animate(_tick, 1.f, 0.5f, _keys);
    if (_view.Pose(0).position.X != 2.25f || _view.Objects()[0].Values()[0].value != 3.f ||
        _view.Objects()[0].extra.get() != _first || _source.Read()[0].Values()[0].value != 2.f ||
        _view.Pose(1).position.X != 0)
    {
        return 5;
    }
    auto _assembly = Script::Assembly::FromAOT();
    constexpr sf4 INPUTS[]{ 3.f, 7.f };
    Script::Context _context;
    _context.inputs = INPUTS;
    _context.entity = "target";
    const auto* _readTarget = _assembly.Lookup("ReadTarget");
    if (!_readTarget || !_readTarget->Native() || Script::Execute(*_readTarget, 1.f, _context) != 7.f)
    {
        return 8;
    }
    const auto* _function = _assembly.Lookup("UpdateEntity");
    if (!_function || !_function->Native())
    {
        return 6;
    }
    const Runtime::SceneProgram _native(FlintStd::move(_assembly), "Motion");
    Presentation::SceneView _compiled{ _source };
    _compiled.Sync(_native);
    const auto _step = _native.BindContext("UpdateEntity");
    _compiled.Animate(_step, 0.5f, 0.5f, _keys);
    _compiled.Animate(_step, 1.f, 0.5f, _keys);
    if (_compiled.Pose(0).position.X != _view.Pose(0).position.X ||
        _compiled.Objects()[0].Values()[0].value != _view.Objects()[0].Values()[0].value ||
        _compiled.Pose(1).position.X != 0)
    {
        return 7;
    }
    return 0;
}
