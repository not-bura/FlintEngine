#include "Application/Scene/SceneSerializer.h"
#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Filesystem.h"
#include "Domain/Std/Math.h"
#include "Domain/Std/Memory.h"

#include "Domain/Scene/SceneData.h"
#include "Presentation/Application.h"
#include "Presentation/GUI.h"
#include "Presentation/Scene/Viewport.h"
#include "Domain/Script/Assembly.h"
#include <map>
#include <cmath>
#include "Infrastructure/IO/TextFile.h"
#include <algorithm>
#include <shellapi.h>

using namespace FlintEngine;

int FlintEngine::RunApplication(Window& window)
{
    try
    {
        Runtime::SceneData _scene;
        int _argc = 0;
        const auto _argv = CommandLineToArgvW(GetCommandLineW(), &_argc);
        const FlintStd::unique_ptr<void, decltype(&LocalFree)> _args(_argv, LocalFree);
        const auto _root = IO::ExecutableDirectory().Join(UTF8Text("Scenes"));
        FlintStd::map<ui4, Path> _shortcuts;
        for (const auto& _entry : FlintStd::filesystem::directory_iterator(_root.Native()))
        {
            if (_entry.path().extension() != ".flint")
            {
                continue;
            }
            auto _path = _entry.path();
            const auto _script = Script::Assembly::Load(Path::FromNative(_path.replace_extension(".fassembly")));
            if (const auto* _key = _script.Lookup("Shortcut"))
            {
                const auto _digit = Script::Execute(*_key, 0);
                if (!(_digit >= 0 && _digit <= 9) || _digit != FlintStd::floor(_digit) ||
                    !_shortcuts.emplace('0' + static_cast<ui4>(_digit), Path::FromNative(_entry.path())).second)
                {
                    throw FlintStd::runtime_error("Expected a unique scene shortcut digit");
                }
            }
        }
        const auto _project = [&](ui4 key)
        { return Runtime::SceneSerializer::Read(IO::ReadText(_shortcuts.at(key))); };
        if (_argc > 2)
        {
            throw FlintStd::runtime_error("Expected at most one scene");
        }
        _scene = _argc == 2 ? Runtime::SceneSerializer::Read(IO::ReadText(Path::FromNative(_argv[1]))) : _project('2');
        if (!_scene.active)
        {
            throw FlintStd::runtime_error("Expected an active scene");
        }
        Runtime::SceneObjects _source(FlintStd::move(_scene.objects));
        auto _runtime = Runtime::CreateViewport(window.NativeHandle(), _source, false, nullptr);
        auto _last = GetTickCount64();
        return window.Run(
            [&](const MSG& message)
            {
                if (message.message == WM_KEYDOWN && _shortcuts.contains(static_cast<ui4>(message.wParam)) &&
                    !(message.lParam & (1 << 30)))
                {
                    auto _next = _project(static_cast<ui4>(message.wParam));
                    _runtime.reset();
                    _source = Runtime::SceneObjects(FlintStd::move(_next.objects));
                    _runtime = Runtime::CreateViewport(window.NativeHandle(), _source, false, nullptr);
                    _last = GetTickCount64();
                    return true;
                }
                return _runtime->Message(message);
            },
            [&]
            {
                const auto _now = GetTickCount64();
                _runtime->Frame(float((FlintStd::min)(_now - _last, 100ULL)) * 0.001f, true);
                _last = _now;
            });
    }
    catch (const FlintStd::exception& error)
    {
        MessageBoxA(nullptr, error.what(), "FlintEngine Vulkan", MB_ICONERROR);
        return 1;
    }
}
