#include "SceneData.h"
#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Text.h"

namespace FlintEngine::Runtime
{
    bool SceneData::ValidName(const UTF8Text& name)
    {
        return name.View().size() <= 128 && name.View().find_first_not_of(' ') != UTF8StringView::NPOS &&
               FlintStd::ranges::none_of(name.View(), [](UTF8Char c) { return c.Value() < 32; });
    }

    FlintEngine::List<SceneObject> SceneData::Defaults()
    {
        return {
            { UTF8Text("camera"), UTF8Text("Main Camera"), UTF8Text("Camera"), { { 0, 1, -10 } } },
            { UTF8Text("light"), UTF8Text("Directional Light"), UTF8Text("Light"), { { 0, 3, 0 }, { 50, -30, 0 } } },
            { UTF8Text("cube"), UTF8Text("Cube"), UTF8Text("Mesh Renderer"), {} }
        };
    }
}
