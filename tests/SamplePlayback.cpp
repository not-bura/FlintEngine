#include "Domain/Std/Streams.h"
#include "Domain/Std/Text.h"

#include "SceneFixtures.h"
#include "VulkanViewport.h"
#include "EditorHost.h"
#include "WorkspaceFile.h"
#include "Win32Renderer.h"
#include "Infrastructure/IO/TextFile.h"
#include <iostream>

using namespace FlintEngine;
using namespace FlintEngine::Editor;

static int CheckPlayback()
{
    const auto _parent = CreateWindowW(L"Static", L"Test", WS_POPUP | WS_CLIPCHILDREN, 0, 0, 1280, 720, nullptr,
                                       nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!_parent)
    {
        return 1;
    }
    bool _failed = false;
    const auto _error = [&](const UTF8Text& text)
    {
        _failed = true;
        FlintStd::cerr << text.View() << FlintStd::endl;
    };
    size _picked = 0;
    ScenePlayback _playback;
    SceneSession _scene = SceneSession::Empty();
    VulkanViewport _sceneView(_parent, false, [&](size index) { _picked = index; }, _error);
    VulkanViewport _previewView(_parent, true, [](size) {}, _error);
    const UI::Rect _bounds{ 640, 0, 640, 360 };
    for (const auto component : Samples::SAMPLE_COMPONENTS)
    {
        const UTF8String _name(component.substr(7));
        FlintStd::cout << _name << FlintStd::endl;
        const auto _file = Path::FromUTF8(UTF8Text(PROJECT_ROOT + _name + "/" + _name + ".flint"));
        _scene = SceneSession::Restore(IO::ReadText(_file));
        const auto _original = _scene.Snapshot();
        const auto _initial = _sceneView.Frames();
        _sceneView.Sync({ 0, 0, 640, 360 }, _scene, _playback);
        _previewView.Sync(_bounds, _scene, _playback);
        const auto _window = _previewView.Handle();
        const auto _tick = [&]()
        {
            _playback.Advance(0.025f);
            _sceneView.Tick(0.025f);
            _previewView.Tick(0.025f);
        };
        const auto _command = [&](PlaybackCommand command)
        {
            _playback.Command(command, _scene);
            _sceneView.Sync({ 0, 0, 640, 360 }, _scene, _playback);
            _previewView.Sync(_bounds, _scene, _playback);
        };
        if (_failed || _sceneView.Frames() <= _initial || GetParent(_window) != _parent ||
            !IsChild(_parent, _sceneView.Handle()))
        {
            return 2;
        }
        if (_name == "Shapes2D")
        {
            SendMessageW(_sceneView.Handle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(320, 140));
            if (_picked != 2)
            {
                return 3;
            }
        }
        _command(PlaybackCommand::Play);
        const auto _sceneStart = _sceneView.Frames();
        const auto _start = _previewView.Frames();
        SendMessageW(_window, WM_KEYDOWN, 'M', 0);
        _tick();
        if (_previewView.Frames() <= _start || _window != _previewView.Handle() || _sceneView.Frames() <= _sceneStart ||
            _playback.world.elapsed != double(0.025f) || _playback.world.commands.size() != 1)
        {
            return 4;
        }
        _command(PlaybackCommand::Pause);
        const auto _paused = _previewView.Frames();
        const auto _scenePaused = _sceneView.Frames();
        const auto _time = _playback.world.elapsed;
        _tick();
        if (_previewView.Frames() != _paused || _sceneView.Frames() != _scenePaused || _playback.world.elapsed != _time)
        {
            return 5;
        }
        _command(PlaybackCommand::Step);
        _tick();
        if (_previewView.Frames() != _paused + 1 || _sceneView.Frames() != _scenePaused + 1 ||
            _playback.world.elapsed != _time + 1.f / 60)
        {
            return 6;
        }
        if (_name == "Shapes2D")
        {
            auto& _live = _playback.Current(_scene);
            _live.Select(2);
            auto _transform = _live.Selected().transform;
            _transform.position.X += 5;
            _live.Change(_transform);
            _sceneView.Sync({ 0, 0, 640, 360 }, _scene, _playback);
            _previewView.Sync(_bounds, _scene, _playback);
            SendMessageW(_sceneView.Handle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(320, 140));
            if (_picked == 2 || _previewView.Frames() != _paused + 2 || _scene.Snapshot() != _original)
            {
                return 13;
            }
        }
        _command(PlaybackCommand::Resume);
        _tick();
        if (_previewView.Frames() <= _paused + 1)
        {
            return 7;
        }
        _previewView.Sync({}, _scene, _playback);
        const auto _hidden = _previewView.Frames();
        const auto _visible = _sceneView.Frames();
        const auto _before = _playback.world.elapsed;
        _tick();
        if (_previewView.Frames() != _hidden || _sceneView.Frames() != _visible + 1 ||
            _playback.world.elapsed != _before + double(0.025f))
        {
            return 14;
        }
        _previewView.Sync({ 640, 0, 512, 288 }, _scene, _playback);
        _tick();
        _command(PlaybackCommand::Stop);
        _tick();
        if (_failed || _window != _previewView.Handle() || _playback.scene.Active() ||
            _playback.Current(_scene).Snapshot() != _original)
        {
            return 8;
        }
    }
    const auto _view = Parse("button#test \"Toggle\"");
    const auto _click = [&]()
    {
        _previewView.Sync(_bounds, _scene, _playback, _view);
        const auto _frames = _previewView.Frames();
        SendMessageW(_previewView.Handle(), WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(20, 20));
        SendMessageW(_previewView.Handle(), WM_LBUTTONUP, 0, MAKELPARAM(20, 20));
        return _previewView.Frames() > _frames;
    };
    if (_click())
    {
        return 24;
    }
    for (auto command : { PlaybackCommand::Play, PlaybackCommand::Pause, PlaybackCommand::Step,
                          PlaybackCommand::Resume, PlaybackCommand::Stop })
    {
        _playback.Command(command, _scene);
        const bool _interactive = command == PlaybackCommand::Play || command == PlaybackCommand::Resume;
        if (_click() != _interactive || _failed)
        {
            return 25;
        }
    }
    DestroyWindow(_parent);
    return 0;
}

// Run in a fresh process so synchronous scene rendering cannot stall the test window's message queue.
static int CheckUIProject()
{
    EditorHost _host;
    const auto _project = Path::FromUTF8(UTF8Text(PROJECT_ROOT "UIShowcase/UIShowcase.flint"));
    if (!_host.InitializeProjects(_project.Native().c_str()))
    {
        return 21;
    }
    const auto _editor = _host.CreateWindowHandle(GetModuleHandleW(nullptr));
    if (!_editor)
    {
        return 22;
    }
    SetWindowPos(_editor, nullptr, GetSystemMetrics(SM_XVIRTUALSCREEN) - 1500, 0, 1280, 800,
                 SWP_NOACTIVATE | SWP_NOZORDER | SWP_SHOWWINDOW);
    for (si4 pass = 0; pass < 2; ++pass)
    {
        SendMessageW(_editor, WM_PAINT, 0, 0);
        const auto _previewView = FindWindowExW(_editor, nullptr, L"FlintVulkanViewport", L"Preview");
        RECT _bounds{};
        if (!IsWindowVisible(_previewView) || !GetClientRect(_previewView, &_bounds) || !_bounds.right || !_bounds.bottom)
        {
            FlintStd::cerr << "Preview unavailable on pass " << pass << ", handle " << _previewView << FlintStd::endl;
            DestroyWindow(_editor);
            return 23;
        }
        const auto _point = MAKELPARAM(_bounds.right / 8, _bounds.bottom * 59 / 100);
        SendMessageW(_previewView, WM_LBUTTONDOWN, MK_LBUTTON, _point);
        SendMessageW(_previewView, WM_LBUTTONUP, 0, _point);
        if (!pass)
        {
            SendMessageW(_editor, WM_KEYDOWN, VK_F5, 0);
        }
    }
    SendMessageW(_editor, WM_CLOSE, 0, 0);
    return 0;
}

static int CheckDocking()
{
    // NOTE: Exercise the real toolbar and docking callbacks with the window outside the desktop.
    EditorHost _host;
    const auto _editor = _host.CreateWindowHandle(GetModuleHandleW(nullptr));
    if (!_editor)
    {
        return 9;
    }
    SetWindowPos(_editor, nullptr, GetSystemMetrics(SM_XVIRTUALSCREEN) - 1500, 0, 1280, 800,
                 SWP_NOACTIVATE | SWP_NOZORDER | SWP_SHOWWINDOW);
    UpdateWindow(_editor);
    const auto _click = [&](int x, int y)
    {
        SendMessageW(_editor, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(x, y));
        SendMessageW(_editor, WM_LBUTTONUP, 0, MAKELPARAM(x, y));
        UpdateWindow(_editor);
    };
    _click(60, 118);
    const auto _scenePanel = FindWindowExW(_editor, nullptr, L"FlintVulkanViewport", L"Scene");
    if (!IsWindowVisible(_scenePanel))
    {
        return 10;
    }
    _click(605, 36);
    const auto _previewPanel = FindWindowExW(_editor, nullptr, L"FlintVulkanViewport", L"Preview");
    if (!IsWindowVisible(_previewPanel) || IsWindowVisible(_scenePanel) || GetAncestor(_previewPanel, GA_ROOT) != _editor)
    {
        return 11;
    }
    _click(640, 36);
    _click(675, 36);
    _click(640, 36);
    _click(605, 36);
    if (!IsWindowVisible(_previewPanel))
    {
        return 12;
    }
    RECT _before{};
    GetWindowRect(_previewPanel, &_before);
    MapWindowPoints(nullptr, _editor, reinterpret_cast<POINT*>(&_before), 2);
    const auto _text = CreateDirectWriteRasterizer();
    const auto _tab = _before.left + _text->Rasterize("Scene", 1024).width + Docking::TAB_PADDING + 12;
    const auto _target = MAKELPARAM(_before.right - 8, (_before.top + _before.bottom) / 2);
    SendMessageW(_editor, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(_tab, _before.top - 12));
    SendMessageW(_editor, WM_MOUSEMOVE, MK_LBUTTON, _target);
    UpdateWindow(_editor);
    const auto _region = CreateRectRgn(0, 0, 0, 0);
    const auto _width = _before.right - _before.left;
    const auto _middle = (_before.bottom - _before.top) / 2;
    const bool _preview = GetWindowRgn(_previewPanel, _region) != ERROR && !PtInRegion(_region, _width - 1, _middle) &&
                          PtInRegion(_region, _width - 8, _middle);
    DeleteObject(_region);
    SendMessageW(_editor, WM_LBUTTONUP, 0, _target);
    UpdateWindow(_editor);
    RECT _left{}, _right{};
    GetWindowRect(_scenePanel, &_left);
    GetWindowRect(_previewPanel, &_right);
    if (!_preview || !IsWindowVisible(_scenePanel) || !IsWindowVisible(_previewPanel) ||
        _left.right + Docking::DIVIDER_WIDTH != _right.left || _right.right - _left.left != _before.right - _before.left)
    {
        return 15;
    }
    SendMessageW(_editor, WM_CLOSE, 0, 0);
    return 0;
}

int main(int argc, char** argv)
{
    if (argc == 2 && UTF8StringView(argv[1]) == "--ui-project")
    {
        return CheckUIProject();
    }
    const auto _result = argc == 2 && UTF8StringView(argv[1]) == "--docking" ? CheckDocking() : CheckPlayback();
    if (_result)
    {
        FlintStd::cerr << "Playback check failed at stage " << _result << FlintStd::endl;
    }
    return _result;
}
