#include "Domain/Std/Text.h"

#include "Presentation/GUI.h"
#include <string_view>

using namespace FlintEngine;

int main()
{
    const auto _instance = GetModuleHandleW(nullptr);
    constexpr auto TEXT_VALUE = u8"起動🔥extra";
    const UTF8StringView _title{ TEXT_VALUE, sizeof(u8"起動🔥") - 1 };
    auto _window = Window::TryCreate(_instance, SW_HIDE, _title, 320, 180);
    if (!_window)
    {
        return 1;
    }

    wchar_t _buffer[32]{};
    GetWindowTextW(_window->NativeHandle(), _buffer, 32);
    RECT _rect{};
    GetClientRect(_window->NativeHandle(), &_rect);
    if (FlintStd::wstring_view{ _buffer } != L"起動🔥" || _rect.right != 320 || _rect.bottom != 180)
    {
        return 2;
    }

    si4 _frames = 0;
    const auto _result = _window->Run([&]()
    {
        ++_frames;
        PostMessageW(_window->NativeHandle(), WM_CLOSE, 0, 0);
    });
    return _result == 0 && _frames == 1 && !IsWindow(_window->NativeHandle()) ? 0 : 3;
}
