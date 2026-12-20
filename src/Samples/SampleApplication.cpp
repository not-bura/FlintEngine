#include "Runtime/SceneData.h"
#include "Presentation/Application.h"
#include "Presentation/GUI.h"
#include "Runtime/Viewport.h"
#include "Script/Assembly.h"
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
        const std::unique_ptr<void, decltype(&LocalFree)> _args(_argv, LocalFree);
        const auto _root = IO::ExecutableDirectory().Join(UTF8Text("Scenes"));
        std::map<ui4, std::filesystem::path> _shortcuts;
        for (const auto& _entry : std::filesystem::directory_iterator(_root.Native()))
        {
            if (_entry.path().extension() != ".flint")
            {
                continue;
            }
            auto _path = _entry.path();
            const auto _script = Script::Assembly::Load(_path.replace_extension(".fassembly"));
            if (const auto* _key = _script.Lookup("Shortcut"))
            {
                const auto _digit = Script::Execute(*_key, 0);
                if (!(_digit >= 0 && _digit <= 9) || _digit != std::floor(_digit) ||
                    !_shortcuts.emplace('0' + static_cast<ui4>(_digit), _entry.path()).second)
                {
                    throw std::runtime_error("Expected a unique scene shortcut digit");
                }
            }
        }
        const auto _project = [&](ui4 key)
        { return Runtime::SceneData::Read(IO::ReadText(Path::FromNative(_shortcuts.at(key)))); };
        if (_argc > 2)
        {
            throw std::runtime_error("Expected at most one scene");
        }
        _scene = _argc == 2 ? Runtime::SceneData::Read(IO::ReadText(Path::FromNative(_argv[1]))) : _project('2');
        if (!_scene.active)
        {
            throw std::runtime_error("Expected an active scene");
        }
        Runtime::SceneObjects _source(std::move(_scene.objects));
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
                    _source = Runtime::SceneObjects(std::move(_next.objects));
                    _runtime = Runtime::CreateViewport(window.NativeHandle(), _source, false, nullptr);
                    _last = GetTickCount64();
                    return true;
                }
                return _runtime->Message(message);
            },
            [&]
            {
                const auto _now = GetTickCount64();
                _runtime->Frame(float((std::min)(_now - _last, 100ULL)) * 0.001f, true);
                _last = _now;
            });
    }
    catch (const std::exception& error)
    {
        MessageBoxA(nullptr, error.what(), "FlintEngine Vulkan", MB_ICONERROR);
        return 1;
    }
}
