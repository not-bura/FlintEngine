#include "Viewport.h"

namespace FlintEngine::Runtime
{
    bool HandleInput(ViewportState& world, const MSG& message)
    {
        const auto _key = message.wParam;
        if (message.message == WM_KILLFOCUS || _key == VK_SPACE)
        {
            world.aligned = message.message == WM_KEYDOWN;
            return true;
        }
        if (_key < 256 && _key != 'G' && (message.message == WM_KEYDOWN || message.message == WM_KEYUP))
        {
            if (message.message == WM_KEYDOWN && !(message.lParam & (1LL << 30)))
            {
                world.commands.push_back(static_cast<ui4>(_key));
            }
            return true;
        }
        return false;
    }
}
