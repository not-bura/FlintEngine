#include "Application/Scene/SceneSerializer.h"
#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Memory.h"
#include "Domain/Std/Text.h"
#include "Domain/Std/Time.h"

#include "AndroidRenderer.h"
#include "Presentation/Application.h"
#include "Presentation/GUI.h"
#include "Domain/Scene/SceneData.h"
#include <android/log.h>
#include <chrono>

using namespace FlintEngine;
using namespace FlintEngine::Runtime;
using namespace FlintEngine::Presentation;

namespace
{
    UTF8String Asset(Window& window, const char* name)
    {
        FlintStd::unique_ptr<AAsset, decltype(&AAsset_close)> _asset(
            AAssetManager_open(window.Assets(), name, AASSET_MODE_BUFFER), AAsset_close);
        if (!_asset)
        {
            return {};
        }
        const auto* _bytes = static_cast<const char*>(AAsset_getBuffer(_asset.get()));
        if (!_bytes)
        {
            throw FlintStd::runtime_error("Cannot read APK asset");
        }
        return UTF8String(_bytes, AAsset_getLength(_asset.get()));
    }
}

si4 FlintEngine::RunApplication(Window& window)
{
    try
    {
        SceneObjects _objects(SceneSerializer::Read(UTF8Text(Asset(window, "main.flint"))).objects);
#ifdef FLINT_SCENE_AOT
        const SceneProgram _program(Script::Assembly::AOTGame());
#else
        auto _bytes = Asset(window, "Game.fassembly");
        const auto _program = _bytes.empty() ? SceneProgram{} : SceneProgram(Script::Assembly::FromBytes(FlintStd::move(_bytes)));
#endif
        const auto _update = _program.BindContext("UpdateEntity");
        SceneView _scene{ _objects };
        _scene.Sync(_program);
        Scene2D _shapes(_objects.Read());
        const auto _palette = [&](Shape shape, ui4 slot)
        {
            const auto _fallback = shape == Shape::Circle ? Vector3{ 0.16f, 0.9f, 0.72f } :
                                   shape == Shape::Triangle ? Vector3{ 1, 0.45f, 0.25f } : Vector3{ 0.23f, 0.45f, 1 };
            return Vector3{ _program.Value("ColorRed", _fallback.X, slot), _program.Value("ColorGreen", _fallback.Y, slot),
                            _program.Value("ColorBlue", _fallback.Z, slot) };
        };
        FlintStd::unique_ptr<AndroidRenderer> _renderer;
        window.onSurfaceLost = [&]() { _renderer.reset(); };
        const auto _start = FlintStd::chrono::steady_clock::now();
        sf4 _last = 0;
        const auto _result = window.Run([&]()
        {
            if (!_renderer)
            {
                _renderer = FlintStd::make_unique<AndroidRenderer>();
                _renderer->Open(window.NativeHandle(), _program, _scene);
            }
            const FlintStd::chrono::duration<sf4> _elapsed = FlintStd::chrono::steady_clock::now() - _start;
            const auto _seconds = _elapsed.count();
            if (_update)
            {
                const FlintEngine::Array<ui1, 256> _keys{};
                _scene.Animate(_update, _seconds, FlintStd::min(_seconds - _last, 0.1f), _keys);
                _shapes.Sync(_scene.Objects(), _scene.transforms);
            }
            _last = _seconds;
            const auto _blue = _program.Value("BackgroundBlue", 0.14f, _seconds);
            if (!_renderer->Render(_scene, _shapes, _blue, _palette))
            {
                _renderer.reset();
            }
        });
        window.onSurfaceLost = {};
        return _result;
    }
    catch (const FlintStd::exception& error)
    {
        window.onSurfaceLost = {};
        __android_log_write(ANDROID_LOG_ERROR, "FlintEngine", error.what());
        return 1;
    }
}
