#include "Domain/Std/Errors.h"
#include "Domain/Std/Memory.h"

#include "ViewCanvas.h"
#include "WorkspaceFile.h"
#include <windowsx.h>

namespace FlintEngine::Editor
{
    namespace
    {
        struct Preview
        {
            Path path;
            FlintStd::unique_ptr<ViewCanvas> canvas;

            void Reload(HWND window)
            {
                canvas = FlintStd::make_unique<ViewCanvas>(LoadLayout(path));
                SetWindowTextW(window, (L"Flint UI   /   " + path.Native().filename().wstring() + L"   /   F5 Reload").c_str());
                InvalidateRect(window, nullptr, FALSE);
            }

            void Draw(HWND window)
            {
                RECT _client{};
                GetClientRect(window, &_client);
                if (!_client.right || !_client.bottom || !canvas)
                {
                    return;
                }
                if (!canvas->Draw(window, _client.right, _client.bottom))
                {
                    InvalidateRect(window, nullptr, FALSE);
                }
            }
        };

        LRESULT CALLBACK PreviewProc(HWND window, UINT message, WPARAM key, LPARAM data)
        {
            auto* _view = reinterpret_cast<Preview*>(GetWindowLongPtrW(window, GWLP_USERDATA));
            if (!_view)
            {
                return DefWindowProcW(window, message, key, data);
            }
            try
            {
                switch (message)
                {
                case WM_KEYDOWN:
                    if (key == VK_F5)
                    {
                        _view->Reload(window);
                        return 0;
                    }
                    break;
                case WM_LBUTTONUP:
                    if (_view->canvas && _view->canvas->Toggle(GET_X_LPARAM(data), GET_Y_LPARAM(data)))
                    {
                        InvalidateRect(window, nullptr, FALSE);
                    }
                    return 0;
                case WM_SIZE:
                    InvalidateRect(window, nullptr, FALSE);
                    return 0;
                case WM_PAINT:
                    ValidateRect(window, nullptr);
                    _view->Draw(window);
                    return 0;
                case WM_CLOSE:
                    _view->canvas.reset();
                    DestroyWindow(window);
                    return 0;
                case WM_DESTROY:
                    PostQuitMessage(0);
                    return 0;
                }
            }
            catch (const FlintStd::exception& error)
            {
                SetWindowTextA(window, error.what());
                return 0;
            }
            return DefWindowProcW(window, message, key, data);
        }
    }

    int RunViewPreview(HINSTANCE instance, int show, const wchar_t* path)
    {
        Preview _view{ Path::FromNative(path) };
        WNDCLASSW _class{};
        _class.hInstance = instance;
        _class.lpfnWndProc = PreviewProc;
        _class.hCursor = LoadCursorW(nullptr, IDC_ARROW);
        _class.lpszClassName = L"FlintViewPreview";
        if (!RegisterClassW(&_class))
        {
            return 1;
        }
        const auto _window = CreateWindowW(_class.lpszClassName, L"Flint UI", WS_OVERLAPPEDWINDOW,
            CW_USEDEFAULT, CW_USEDEFAULT, 940, 680, nullptr, nullptr, instance, nullptr);
        if (!_window)
        {
            return 1;
        }
        SetWindowLongPtrW(_window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(&_view));
        SendMessageW(_window, WM_KEYDOWN, VK_F5, 0);
        ShowWindow(_window, show);
        MSG _message{};
        while (GetMessageW(&_message, nullptr, 0, 0) > 0)
        {
            TranslateMessage(&_message);
            DispatchMessageW(&_message);
        }
        return 0;
    }
}
