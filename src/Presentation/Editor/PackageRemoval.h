#pragma once

#include "PackageStore.h"
#include "Domain/Std/Text.h"
#include "Presentation/UI/UI.h"
#include <windows.h>

namespace FlintEngine::Editor
{
    struct PackageRemoval
    {
        HWND owner = nullptr;
        PackageStore::File root;
        FlintStd::string id, version;
        bool confirm = false;

        struct Layout
        {
            UI::Rect card, cancel, remove;
        };

        static Layout Arrange(UI::Rect area);
        void Emit(UI::DrawCommandBuffer& buffer, UI::Rect area) const;
        void Handle(PackageStore& store, UI::Rect area, UINT message, WPARAM key, si4 x, si4 y,
                    FlintStd::string& status);
    };
}
