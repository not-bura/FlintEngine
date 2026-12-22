#include "Domain/Std/Errors.h"
#include "Domain/Std/Streams.h"
#include "Domain/Std/Time.h"

#include "Layout.h"
#include "WorkspaceFile.h"
#include <chrono>
#include <iostream>

using namespace FlintEngine;
using namespace FlintEngine::Editor;

namespace
{
    template<class Work>
    void Measure(ui4 count, Work work)
    {
        using Clock = FlintStd::chrono::steady_clock;
        work(0);
        const auto _start = Clock::now();
        for (ui4 i = 0; i < count; ++i)
        {
            work(i);
        }
        const auto _elapsed = FlintStd::chrono::duration<double, FlintStd::micro>(Clock::now() - _start);
        FlintStd::cout << _elapsed.count() / count << ' ';
    }
}

int main()
{
    SceneSession _scene;
    Workspace _workspace(LoadLayout(DefaultLayout()), _scene);
    Measure(3000, [&](ui4 i) { _workspace.Arrange({ 0, 0, 1280 + static_cast<si4>(i % 100), 800 }); });
    for (ui4 i = 0; i < 125; ++i)
    {
        _scene.Create();
    }
    const auto _data = _scene.Snapshot();
    Measure(200, [&](ui4)
    {
        if (SceneSession::Restore(_data).Objects().size() != 128)
        {
            throw FlintStd::runtime_error("Restore failed");
        }
    });
    Measure(30000, [&](ui4)
    {
        if (_scene.Snapshot() != _data)
        {
            throw FlintStd::runtime_error("Snapshot changed");
        }
    });
    Measure(200, [&](ui4 i)
    {
        _scene.Select(i % 2);
        if (_scene.CachedSnapshot().Empty())
        {
            throw FlintStd::runtime_error("Missing snapshot");
        }
    });
    Measure(3000, [&](ui4)
    {
        if (_scene.ForPlayback().Objects().size() != 128)
        {
            throw FlintStd::runtime_error("Playback copy failed");
        }
    });
    Measure(3000, [&](ui4)
    {
        auto _play = _scene.ForPlayback();
        _play.Change({ { 1, 2, 3 } });
        if (_play.Selected().transform.position.X != 1)
        {
            throw FlintStd::runtime_error("Playback edit failed");
        }
    });
    FlintStd::cout << '\n';
}
