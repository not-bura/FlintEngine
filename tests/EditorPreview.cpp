#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Text.h"

#include "Layout.h"
#include "SceneFixtures.h"
#include <algorithm>
#include "Infrastructure/IO/TextFile.h"
#include "WorkspaceFile.h"

using namespace FlintEngine;
using namespace FlintEngine::Editor;

int main()
{
    const auto _source = LoadLayout(DefaultLayout());
    for (size i = 0; i < Samples::SAMPLE_COMPONENTS.size(); ++i)
    {
        const UTF8String _name(Samples::SAMPLE_COMPONENTS[i].substr(7));
        const auto _file = Path::FromUTF8(UTF8Text(PROJECT_ROOT + _name + "/" + _name + ".flint"));
        const auto _loaded = SceneSession::Restore(IO::ReadText(_file));
        auto _copy = SceneSession::Restore(_loaded.Snapshot());
        if (!FlintStd::ranges::any_of(_copy.Objects(),
                                 [&](const auto& object) { return object.Has(Samples::SAMPLE_COMPONENTS[i]); }) ||
            _copy.Snapshot() != _loaded.Snapshot())
        {
            return 10 + static_cast<int>(i);
        }
        Workspace _view(_source, _copy);
        _view.Arrange({ 0, 0, 1280, 800 });
        for (const auto panel : _view.docking.Panels())
        {
            const auto _id = _source->Get(_source->elements[panel.value].id);
            if (_id == "preview" || _id == "scene")
            {
                _view.docking.Select(panel);
                _view.Arrange({ 0, 0, 1280, 800 });
                const auto _r = _view.ViewportBounds(panel, _id == "preview");
                if (_r.width <= 0 || _r.height <= 0)
                {
                    return 2;
                }
            }
        }
    }
    return 0;
}
