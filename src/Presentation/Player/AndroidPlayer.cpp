#include "AndroidRenderer.h"
#include "Presentation/Application.h"
#include "Presentation/GUI.h"
#include "Runtime/SceneData.h"
#include <android/log.h>
#include <chrono>

using namespace FlintEngine;
using namespace FlintEngine::Runtime;
using namespace FlintEngine::Presentation;

extern "C" float FLINT_SCRIPT_EXPORT(ColorRed)(float) __attribute__((weak));
extern "C" float FLINT_SCRIPT_EXPORT(ColorGreen)(float) __attribute__((weak));
extern "C" float FLINT_SCRIPT_EXPORT(ColorBlue)(float) __attribute__((weak));
extern "C" float FLINT_SCRIPT_EXPORT(BackgroundBlue)(float) __attribute__((weak));

namespace
{
    std::string Asset(Window& window, const char* name)
    {
        std::unique_ptr<AAsset, decltype(&AAsset_close)> _asset(
            AAssetManager_open(window.Assets(), name, AASSET_MODE_BUFFER), AAsset_close);
        if (!_asset)
        {
            return {};
        }
        const auto* _bytes = static_cast<const char*>(AAsset_getBuffer(_asset.get()));
        if (!_bytes)
        {
            throw std::runtime_error("Cannot read APK asset");
        }
        return std::string(_bytes, AAsset_getLength(_asset.get()));
    }
}

si4 FlintEngine::RunApplication(Window& window)
{
    try
    {
        SceneObjects _objects(SceneData::Read(UTF8Text(Asset(window, "main.flint"))).objects);
        auto _bytes = Asset(window, "Game.fassembly");
        const auto _program = _bytes.empty() ? SceneProgram{} : SceneProgram(Script::Assembly::FromBytes(std::move(_bytes)));
        const auto _update = _program.BindContext("UpdateEntity");
        SceneView _scene{ _objects };
        _scene.Sync(_program);
        Scene2D _shapes(_objects.Read());
        const auto _palette = [&](Shape shape, ui4 slot)
        {
            if (FLINT_SCRIPT_EXPORT(ColorRed) && FLINT_SCRIPT_EXPORT(ColorGreen) && FLINT_SCRIPT_EXPORT(ColorBlue))
            {
                return Vector3{ FLINT_SCRIPT_EXPORT(ColorRed)(slot), FLINT_SCRIPT_EXPORT(ColorGreen)(slot),
                                FLINT_SCRIPT_EXPORT(ColorBlue)(slot) };
            }
            const auto _fallback = shape == Shape::Circle ? Vector3{ 0.16f, 0.9f, 0.72f } :
                                   shape == Shape::Triangle ? Vector3{ 1, 0.45f, 0.25f } : Vector3{ 0.23f, 0.45f, 1 };
            return Vector3{ _program.Value("ColorRed", _fallback.X, slot), _program.Value("ColorGreen", _fallback.Y, slot),
                            _program.Value("ColorBlue", _fallback.Z, slot) };
        };
        std::unique_ptr<AndroidRenderer> _renderer;
        window.onSurfaceLost = [&]() { _renderer.reset(); };
        const auto _start = std::chrono::steady_clock::now();
        sf4 _last = 0;
        const auto _result = window.Run([&]()
        {
            if (!_renderer)
            {
                _renderer = std::make_unique<AndroidRenderer>();
                _renderer->Open(window.NativeHandle(), _program, _scene);
            }
            const std::chrono::duration<sf4> _elapsed = std::chrono::steady_clock::now() - _start;
            const auto _seconds = _elapsed.count();
            if (_update)
            {
                const std::array<ui1, 256> _keys{};
                _scene.Animate(_update, _seconds, std::min(_seconds - _last, 0.1f), _keys);
                _shapes.Sync(_scene.Objects(), _scene.transforms);
            }
            _last = _seconds;
            const auto _blue = FLINT_SCRIPT_EXPORT(BackgroundBlue) ? FLINT_SCRIPT_EXPORT(BackgroundBlue)(_seconds)
                                                                 : _program.Value("BackgroundBlue", 0.14f, _seconds);
            if (!_renderer->Render(_scene, _shapes, _blue, _palette))
            {
                _renderer.reset();
            }
        });
        window.onSurfaceLost = {};
        return _result;
    }
    catch (const std::exception& error)
    {
        window.onSurfaceLost = {};
        __android_log_write(ANDROID_LOG_ERROR, "FlintEngine", error.what());
        return 1;
    }
}
