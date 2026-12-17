#include "Win32Shortcuts.h"
#include "Domain/Type.h"
#include <vector>
#include <sddl.h>
#include <format>
#include <stdexcept>

namespace FlintEngine::Editor
{

    Path PersonalShortcutPath(const Path& settings)
    {
        DWORD _bytes{};
        GetTokenInformation(GetCurrentProcessToken(), TokenUser, nullptr, 0, &_bytes);
        std::vector<ui1> _info(_bytes);
        LPWSTR _sid{};
        if (!GetTokenInformation(GetCurrentProcessToken(), TokenUser, _info.data(), _bytes, &_bytes) ||
            !ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER*>(_info.data())->User.Sid, &_sid))
        {
            throw std::runtime_error("Cannot identify the Windows user");
        }
        const auto _name = Path::FromNative(_sid).ToUtf8();
        LocalFree(_sid);
        return settings.Join(Utf8Text("Users")).Join(_name).Join(Utf8Text("Shortcuts.cfg"));
    }

    Utf8Text ShortcutKey(WPARAM key)
    {
        return ShortcutKey(key, (GetKeyState(VK_CONTROL) & 0x8000) != 0, (GetKeyState(VK_MENU) & 0x8000) != 0,
                           (GetKeyState(VK_SHIFT) & 0x8000) != 0);
    }

    Utf8Text ShortcutKey(WPARAM key, bool ctrl, bool alt, bool shift)
    {
        if (key == VK_F10 || (alt && key == VK_F4))
        {
            return {};
        }
        std::string _value;
        if (ctrl)
        {
            _value += "Ctrl+";
        }
        if (alt)
        {
            _value += "Alt+";
        }
        if (shift)
        {
            _value += "Shift+";
        }
        if (key == VK_XBUTTON1 || key == VK_XBUTTON2)
        {
            _value += key == VK_XBUTTON1 ? "MouseBack" : "MouseForward";
        }
        else if (key >= VK_F1 && key <= VK_F12)
        {
            _value += std::format("F{}", key - VK_F1 + 1);
        }
        else if ((key >= 'A' && key <= 'Z') || (key >= '0' && key <= '9'))
        {
            _value += static_cast<char>(key);
        }
        else
        {
            return {};
        }
        return Utf8Text(std::move(_value));
    }
}
