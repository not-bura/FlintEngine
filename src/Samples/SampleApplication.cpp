#include "Runtime/SceneData.h"
#include "Presentation/Application.h"
#include "Presentation/GUI.h"
#include "SampleRuntime.h"
#include "Infrastructure/IO/TextFile.h"
#include <algorithm>
#include <shellapi.h>

using namespace FlintEngine;
using namespace FlintEngine::Samples;

int FlintEngine::RunApplication(Window& window)
{
    try
    {
        Runtime::SceneData _scene;
        int _argc = 0;
        const auto _argv = CommandLineToArgvW(GetCommandLineW(), &_argc);
        const std::unique_ptr<void, decltype(&LocalFree)> _args(_argv, LocalFree);
        if (_argc == 2)
        {
            _scene = Runtime::SceneData::Read(IO::ReadText(Path::FromNative(_argv[1])));
        }
        if (_argc > 1 && (!_scene.active || !SampleMode(_scene.objects)))
        {
            throw std::runtime_error("Expected a Flint sample project");
        }
        const Runtime::SceneObjects _source(std::move(_scene.objects));
        SampleRuntime _runtime(window.NativeHandle(), _source, false);
        auto _last = GetTickCount64();
        return window.Run([&](const MSG& message) { return _runtime.Message(message); },
                          [&]
                          {
                              const auto _now = GetTickCount64();
                              _runtime.Frame(float((std::min)(_now - _last, 100ULL)) * 0.001f, true);
                              _last = _now;
                          });
    }
    catch (const std::exception& error)
    {
        MessageBoxA(nullptr, error.what(), "FlintEngine Vulkan", MB_ICONERROR);
        return 1;
    }
}
