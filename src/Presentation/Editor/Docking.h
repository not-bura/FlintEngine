#pragma once
#include "Domain/Std/Containers.h"
#include "Domain/Std/Values.h"

#include "Presentation/UI/UI.h"
#include <optional>

namespace FlintEngine::Editor
{
    class Docking
    {
    private:
        static constexpr si4 EDGE_DISTANCE = 16;
        static constexpr sf4 EDGE_RATIO = 0.25f;
        struct Fold
        {
            bool enabled = false;
            bool pinned = false;
            UI::Rect toggle{ 0, 0, 0, 0 }, pin{ 0, 0, 0, 0 };
        };
        struct Node
        {
            FlintEngine::List<Node> children;
            FlintEngine::List<UI::Index> tabs;
            UI::Index active;
            UI::Index scrollAnchor;
            si4 scrollOffset = 0;
            si4 visible = 0;
            bool horizontal = false;
            sf4 ratio = 0.5f;
            si4 collapsed = -1;
            si4 lastFold = -1;
            Fold folds[2];
            UI::Rect bounds{ 0, 0, 0, 0 }, divider{ 0, 0, 0, 0 };
        };
        struct ScrollButton
        {
            UI::Index group;
            UI::Rect bounds;
            si4 direction;
            bool enabled;
            UI::Rect viewport;
        };
        struct Tab
        {
            UI::Index panel;
            UI::Rect bounds;
            bool active;
            bool strip = false;
            bool vertical = false;
            UI::Rect label{ 0, 0, 0, 0 };
        };
        enum class Zone
        {
            Center,
            Left,
            Right,
            Top,
            Bottom
        };
        struct Drop
        {
            UI::Index target;
            Zone zone;
            UI::Rect preview;
            UI::Index opposite{ ~ui4(0) };
            si4 position = -1;
        };

        UI::Index m_host, m_drag;
        bool m_floating = false;
        FlintEngine::List<UI::Index> m_panels;
        FlintEngine::List<UI::Index> m_detached;
        FlintEngine::List<si4> m_titleWidths;
        FlintStd::map<ui4, UI::Rect> m_copies;
        Node m_root, m_initial;
        FlintEngine::List<Tab> m_headers;
        FlintEngine::List<ScrollButton> m_scrollButtons;
        FlintEngine::List<UI::Rect> m_backgrounds;
        Node* m_resize = nullptr;
        sf4 m_original = 0;
        si4 m_originalSide = -1;
        si4 m_x = 0, m_y = 0;
        FlintStd::optional<Drop> m_drop;

        Node Build(const UI::Definition& source, UI::Tree& tree, UI::Index index, ui4 depth);
        bool Detached(UI::Index panel) const;
        si4 Measure(Node& node);
        void Place(Node& node, UI::Rect bounds, UI::Tree& tree);
        void PlaceTabs(Node& node, UI::Rect area);
        void PlaceStrip(Node& node, UI::Rect bounds, bool vertical);
        static Node* Find(Node& node, UI::Index panel);
        static Node* At(Node& node, si4 x, si4 y);
        static bool Remove(Node& node, UI::Index panel);
        si4 SplitExtent(UI::Rect bounds, bool row, sf4 ratio, si4 space) const;
        bool TabDrop(si4 x, si4 y);
        Node* FoldFor(UI::Index panel, si4& side);
        bool EdgeDrop(Node& node, si4 x, si4 y);
        static Node* ControlAt(Node& node, si4 x, si4 y);
        static bool Dismiss(Node& node, si4 x, si4 y);
        static void EmitControls(const Node& node, UI::DrawCommandBuffer& buffer, const UI::Tree& tree);
        void Commit();

    public:
        static constexpr si4 ACCENT_HEIGHT = 2;
        static constexpr si4 HEADER_HEIGHT = 24 + ACCENT_HEIGHT;
        static constexpr si4 DIVIDER_WIDTH = 2;
        static constexpr si4 FLOATING_INSET = 6;
        static constexpr si4 FLOATING_HEADER_HEIGHT = HEADER_HEIGHT + FLOATING_INSET;
        static constexpr si4 TAB_PADDING = 12 + 12;
        static constexpr si4 CAPTION_BUTTON_WIDTH = 46;
        Docking(const UI::Definition& source, UI::Tree& tree);
        void SetTitleWidth(UI::Index panel, si4 width);
        void Arrange(UI::Tree& tree, UI::Rect bounds);
        void Emit(UI::DrawCommandBuffer& buffer, const UI::Tree& tree) const;
        void EmitOverlay(UI::DrawCommandBuffer& buffer, const UI::Tree& tree) const;
        bool Select(UI::Index panel);
        bool ExpandAt(si4 x, si4 y);
        bool HasControl(si4 x, si4 y);
        bool DismissOutside(si4 x, si4 y);
        bool ScrollButtonAt(si4 x, si4 y) const;
        bool ScrollTabs(si4 x, si4 y, si4 pixels = 0);
        UI::Index TabAt(si4 x, si4 y) const;
        UI::Index HeaderAt(si4 x, si4 y);
        void AddTab(UI::Index target, UI::Index panel);
        UI::Index TypeOf(UI::Index panel) const;
        UI::Index NextInstance(UI::Index panel) const;
        UI::Rect ContentBounds(const UI::Tree& tree, UI::Index panel) const;
        FlintEngine::List<UI::Index> Tabs(UI::Index panel);
        void MoveTab(UI::Index panel, si4 position);
        bool CanDisableFold(UI::Index panel);
        void DisableFold(UI::Index panel, si4 x, si4 y);
        const FlintEngine::List<UI::Index>& AllPanels() const
        {
            return m_panels;
        }
        FlintEngine::List<UI::Index> AttachedCopies() const;
        FlintEngine::List<UI::Index> Panels() const;
        bool Begin(si4 x, si4 y);
        UI::Index Dragged() const;
        bool Detach(UI::Index panel);
        bool BeginReturn(UI::Index panel);
        bool HasDrop() const;
        static constexpr si4 PREVIEW_BORDER = 3;
        UI::Rect DropPreview() const
        {
            return m_drop ? m_drop->preview : UI::Rect{};
        }
        void Restore(UI::Index panel);
        void Isolate(UI::Index panel);
        void Move(si4 x, si4 y);
        void End(bool cancel);
        bool Busy() const;
        FlintStd::optional<bool> HorizontalDivider(si4 x, si4 y);
        void Reset();
    };
}
