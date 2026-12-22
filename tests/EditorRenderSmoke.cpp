#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Streams.h"
#include "Domain/Std/Time.h"

#include "Layout.h"
#include "Win32Renderer.h"
#include "WorkspaceFile.h"
#include "ShortcutPanel.h"
#include "Infrastructure/IO/ProjectFiles.h"
#include <chrono>
#include <algorithm>
#include <iostream>

using namespace FlintEngine;
using namespace FlintEngine::Editor;

namespace
{
    void DrawFrames(HWND window)
    {
        SceneSession _session;
        const auto _source = LoadLayout(DefaultLayout());
        Workspace _workspace(_source, _session);
        UI::DrawCommandBuffer _commands;
        _workspace.Arrange({ 0, 0, 1280, 800 });
        _workspace.Emit(_commands);
        const auto _text = CreateDirectWriteRasterizer();
        for (const auto* _label : { "File", "Hierarchy and Inspector", "シーン" })
        {
            const auto _mask = _text->Rasterize(_label, 64);
            if (_mask.width > 64 || FlintStd::ranges::none_of(_mask.coverage, [](ui1 a) { return a != 0; }))
            {
                throw FlintStd::runtime_error("Invalid text coverage");
            }
        }
        auto _renderer = CreateWindowRenderer(window);
        const auto _draw = [&]()
        {
            if (!_renderer->Draw(_commands) && !_renderer->Draw(_commands))
            {
                throw FlintStd::runtime_error("No frame presented");
            }
        };
        _draw();
        constexpr si4 _frames = 30;
        const auto _start = FlintStd::chrono::steady_clock::now();
        for (si4 i = 0; i < _frames; ++i)
        {
            _draw();
        }
        const FlintStd::chrono::duration<sf8, FlintStd::milli> _elapsed = FlintStd::chrono::steady_clock::now() - _start;
        FlintStd::cout << _commands.Count() << " commands, " << _frames << " frames, "
                  << _elapsed.count() / _frames << " ms/frame (submission including waits)\n";

        SetWindowPos(window, nullptr, 0, 0, 960, 600, SWP_NOZORDER | SWP_NOACTIVATE);
        IO::ProjectFiles _files;
        Shortcuts _keys(_files);
        ShortcutPanel _panel(_keys);
        _panel.Refresh(_workspace.menu, *_source);
        _workspace.docking.Isolate(_panel.Panel());
        _workspace.Arrange({ 0, 0, 960, 600 });
        _workspace.Emit(_commands, &_panel);
        _draw();

        UI::Tree _gallery(LoadLayout(Path::FromNative(FLINT_SHOWCASE)));
        _gallery.Arrange({ 0, 0, 960, 600 });
        _gallery.Emit(_commands);
        if (_commands.shadows.size() != 5 || _gallery.BoundsOf("fill").width <= 0 ||
            _gallery.StyleOf("locked").enabled || _gallery.StyleOf("publish").radius != 22)
        {
            throw FlintStd::runtime_error("Invalid UI showcase");
        }
        _draw();
    }
}

int main()
{
    const auto _window = CreateWindowW(L"STATIC", L"Editor renderer test", WS_POPUP, 0, 0, 1280, 800, nullptr, nullptr,
                                       GetModuleHandleW(nullptr), nullptr);
    if (!_window)
    {
        return 1;
    }
    si4 _result = 0;
    try
    {
        DrawFrames(_window);
        SetWindowLongPtrW(_window, GWL_EXSTYLE,
                          WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW);
        if (!SetLayeredWindowAttributes(_window, 0, 162, LWA_ALPHA))
        {
            throw FlintStd::runtime_error("Cannot configure preview surface");
        }
        SetWindowPos(_window, nullptr, 0, 0, 1280, 800, SWP_NOZORDER | SWP_NOACTIVATE);
        DrawFrames(_window);
    }
    catch (const FlintStd::exception& error)
    {
        FlintStd::cerr << error.what() << '\n';
        _result = 2;
    }
    DestroyWindow(_window);
    return _result;
}
