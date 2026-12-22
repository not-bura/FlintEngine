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
            FlintStd::string action, value;
        };

        static constexpr const char* sources[]{ "Registry", "In Project", "Updates", "Direct" };
        static constexpr const char* sorts[]{ "Name A-Z", "Name Z-A", "Package ID" };
        static constexpr const char* tabs[]{ "Overview", "Versions", "Dependencies", "Docs", "Changes", "Samples" };

        PackageStore store;
        PackageRemoval removal;
        FlintEngine::List<Button> buttons;
        FlintStd::string selected, version, query, status, document;
        si4 source = 0, sort = 0, tab = 0, first = 0, offset = 0;
        HWND typing = nullptr;
        HANDLE importProcess = nullptr;
        File stage;

        ~PackagePanel();

        void StartImport(HWND window, const File& source);
        bool Poll(HWND window);

        void Sync(const Path& project);
        void Reset();
        static FlintStd::string Lower(FlintStd::string value);
        bool Update(const Package& item) const;

        FlintEngine::List<const Package*> List() const;

        bool Input(HWND window, UINT message, WPARAM key);
        static bool Contains(UI::Rect area, si4 x, si4 y);
        bool Scroll(const UI::Tree& tree, si4 x, si4 y, si4 delta);
        void Add(HWND window);
        void Press(HWND window, FlintStd::string_view id, si4 x, si4 y);
        void Emit(UI::DrawCommandBuffer& buffer, const UI::Tree& tree);
    };
}
