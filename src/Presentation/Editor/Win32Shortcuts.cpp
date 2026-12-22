#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Errors.h"
#include "Domain/Std/Format.h"
#include "Domain/Std/Text.h"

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
        auto _info = FlintEngine::List<ui1>::WithSize(_bytes);
        LPWSTR _sid{};
        if (!GetTokenInformation(GetCurrentProcessToken(), TokenUser, _info.data(), _bytes, &_bytes) ||
            !ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER*>(_info.data())->User.Sid, &_sid))
        {
            throw FlintStd::runtime_error("Cannot identify the Windows user");
        }
        const auto _name = Path::FromNative(_sid).ToUTF8();
        LocalFree(_sid);
        return settings.Join(UTF8Text("Users")).Join(_name).Join(UTF8Text("Shortcuts.cfg"));
    }

    UTF8Text ShortcutKey(WPARAM key)
    {
        return ShortcutKey(key, (GetKeyState(VK_CONTROL) & 0x8000) != 0, (GetKeyState(VK_MENU) & 0x8000) != 0,
                           (GetKeyState(VK_SHIFT) & 0x8000) != 0);
    }

    UTF8Text ShortcutKey(WPARAM key, bool ctrl, bool alt, bool shift)
    {
        if (key == VK_F10 || (alt && key == VK_F4))
        {
            return {};
        }
        FlintStd::string _value;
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
            _value += FlintStd::format("F{}", key - VK_F1 + 1);
        }
        else if ((key >= 'A' && key <= 'Z') || (key >= '0' && key <= '9'))
        {
            _value += static_cast<char>(key);
        }
        else
        {
            return {};
        }
        return UTF8Text(FlintStd::move(_value));
    }
}
