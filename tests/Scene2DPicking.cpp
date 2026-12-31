#include "Domain/Std/Containers.h"

#include "Presentation/Scene/Scene2D.h"
#include <array>

using namespace FlintEngine;
using Runtime::Scene2D;

int main()
{
    FlintEngine::Array<SceneObject, 4> _objects{};
    _objects[0].component = UTF8Text("Rectangle");
    _objects[1].component = UTF8Text("Camera");
    _objects[2].component = UTF8Text("Circle");
    _objects[3].component = UTF8Text("Triangle");
    _objects[3].transform.scale.X = 0;
    const Scene2D _overlap(_objects);
    if (_overlap.Count() != 3 || _overlap.Pick(480, 270, 960, 540) != 2 ||
        _overlap.Pick(501, 291, 960, 540) != 0 || _overlap.Pick(510, 270, 960, 540))
    {
        return 1;
    }

    _objects[3].transform.scale.X = -1;
    const Scene2D _triangle(_objects);
    if (_triangle.Pick(490, 250, 960, 540) != 2 || _triangle.Pick(490, 290, 960, 540) != 3 ||
        _triangle.Pick(480, 270, 0, 0) || _triangle.Pick(-1, 270, 960, 540))
    {
        return 2;
    }

    _objects[1].transform.position.X = 1;
    _objects[1].transform.rotation.Z = 90;
    _objects[3].transform.rotation.Z = 90;
    const Scene2D _camera(_objects);
    if (_camera.Pick(480, 220, 960, 540) != 3 || _camera.Pick(240, 110, 480, 270) != 3 ||
        _camera.Pick(480, 270, 960, 540) || _camera.Pick(490, 200, 960, 540) == 3)
    {
        return 3;
    }
    FlintEngine::Array<SceneObject, 2> _branch{};
    _branch[0].transform.position.X = 2;
    _branch[1].depth = 1;
    _branch[1].component = UTF8Text("Tag");
    _branch[1].SetAdditional({ UTF8Text("Circle") });
    Scene2D _scene(_branch);
    if (_scene.Pick(580, 270, 960, 540) != 1)
    {
        return 4;
    }
    _branch[0].transform.position.X = -2;
    _scene.Update(_branch);
    if (_scene.Pick(380, 270, 960, 540) != 1 || _scene.Pick(580, 270, 960, 540))
    {
        return 5;
    }
    _branch[1].SetAdditional({});
    _scene.Update(_branch);
    if (_scene.Count())
    {
        return 6;
    }
    return 0;
}
