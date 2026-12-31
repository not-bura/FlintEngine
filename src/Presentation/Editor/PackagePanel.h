#pragma once

#include "PackageRemoval.h"
#include "Domain/IO/Path.h"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Text.h"

namespace FlintEngine::Editor
{
    struct PackagePanel
    {
        using Package = PackageStore::Package;
        using File = PackageStore::File;
        struct Button
        {
            UI::Rect bounds;
            UTF8String action, value;
        };

        static constexpr const char* SOURCES[]{ "Registry", "In Project", "Updates", "Direct" };
        static constexpr const char* SORTS[]{ "Name A-Z", "Name Z-A", "Package ID" };
        static constexpr const char* TABS[]{ "Overview", "Versions", "Dependencies", "Docs", "Changes", "Samples" };

        PackageStore store;
        PackageRemoval removal;
        FlintEngine::List<Button> buttons;
        UTF8String selected, version, query, status, document;
        si4 source = 0, sort = 0, tab = 0, first = 0, offset = 0;
        HWND typing = nullptr;
        HANDLE importProcess = nullptr;
        File stage;

        ~PackagePanel();

        void StartImport(HWND window, const File& source);
        bool Poll(HWND window);

        void Sync(const Path& project);
        void Reset();
        static UTF8String Lower(UTF8String value);
        bool Update(const Package& item) const;

        FlintEngine::List<const Package*> List() const;

        bool Input(HWND window, UINT message, WPARAM key);
        static bool Contains(UI::Rect area, si4 x, si4 y);
        bool Scroll(const UI::Tree& tree, si4 x, si4 y, si4 delta);
        void Add(HWND window);
        void Press(HWND window, UTF8StringView id, si4 x, si4 y);
        void Emit(UI::DrawCommandBuffer& buffer, const UI::Tree& tree);
    };
}
