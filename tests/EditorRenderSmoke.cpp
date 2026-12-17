#include "EditorRenderer.h"
#include "WorkspaceFile.h"
#include <chrono>
#include <fstream>
#include <iostream>

using namespace FlintEngine;
using namespace FlintEngine::Editor;

namespace
{
    void DrawFrames(HWND window, HDC target, HGDIOBJ previous, const char* preview)
    {
        SceneSession _session;
        Workspace _workspace(LoadLayout(DefaultLayout()), _session);
        UI::DrawCommandBuffer _commands;
        _workspace.Arrange({ 0, 0, 1280, 800 });
        _workspace.Emit(_commands);
        EditorRenderer _renderer(window);
        const auto _draw = [&]()
        {
            if (!_renderer.Draw(target, _commands) && !_renderer.Draw(target, _commands))
            {
                throw std::runtime_error("No frame presented");
            }
            GdiFlush();
        };
        _draw();
        constexpr si4 _frames = 30;
        const auto _start = std::chrono::steady_clock::now();
        for (si4 i = 0; i < _frames; ++i)
        {
            _draw();
        }
        const std::chrono::duration<sf8, std::milli> _elapsed = std::chrono::steady_clock::now() - _start;
        std::cout << _commands.m_commands.size() << " commands, " << _frames << " frames, "
                  << _elapsed.count() / _frames << " ms/frame (submission including waits)\n";

#ifdef FLINT_TEST_GDI
        if (GetPixel(target, 10, 10) == CLR_INVALID)
        {
            throw std::runtime_error("Cannot read GDI output");
        }
        if (preview)
        {
            BITMAPINFO _info{};
            _info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
            _info.bmiHeader.biWidth = 1280;
            _info.bmiHeader.biHeight = 800;
            _info.bmiHeader.biPlanes = 1;
            _info.bmiHeader.biBitCount = 32;
            std::vector<ui4> _pixels(1280 * 800);
            const auto _bitmap = static_cast<HBITMAP>(GetCurrentObject(target, OBJ_BITMAP));
            SelectObject(target, previous);
            if (GetDIBits(target, _bitmap, 0, 800, _pixels.data(), &_info, DIB_RGB_COLORS) != 800)
            {
                throw std::runtime_error("Cannot read GDI bitmap");
            }
            SelectObject(target, _bitmap);
            BITMAPFILEHEADER _header{};
            _header.bfType = 0x4d42;
            _header.bfOffBits = sizeof(_header) + sizeof(_info.bmiHeader);
            _header.bfSize = _header.bfOffBits + static_cast<DWORD>(_pixels.size() * sizeof(ui4));
            std::ofstream _file(preview, std::ios::binary);
            _file.exceptions(std::ios::badbit | std::ios::failbit);
            _file.write(reinterpret_cast<const char*>(&_header), sizeof(_header));
            _file.write(reinterpret_cast<const char*>(&_info.bmiHeader), sizeof(_info.bmiHeader));
            _file.write(reinterpret_cast<const char*>(_pixels.data()), _pixels.size() * sizeof(ui4));
        }
#endif
        SetWindowPos(window, nullptr, 0, 0, 960, 600, SWP_NOZORDER | SWP_NOACTIVATE);
        _workspace.Arrange({ 0, 0, 960, 600 });
        _workspace.Emit(_commands);
        _draw();
    }
}

int main(int count, char** args)
{
    const auto _window = CreateWindowW(L"STATIC", L"Editor renderer test", WS_POPUP, 0, 0, 1280, 800, nullptr, nullptr,
                                       GetModuleHandleW(nullptr), nullptr);
    if (!_window)
    {
        return 1;
    }
    const auto _dc = GetDC(_window);
    const auto _target = CreateCompatibleDC(_dc);
    const auto _bitmap = CreateCompatibleBitmap(_dc, 1280, 800);
    const auto _previous = SelectObject(_target, _bitmap);
    si4 _result = 0;
    try
    {
        DrawFrames(_window, _target, _previous, count == 2 ? args[1] : nullptr);
    }
    catch (const std::exception& error)
    {
        std::cerr << error.what() << '\n';
        _result = 2;
    }
    SelectObject(_target, _previous);
    DeleteObject(_bitmap);
    DeleteDC(_target);
    ReleaseDC(_window, _dc);
    DestroyWindow(_window);
    return _result;
}
