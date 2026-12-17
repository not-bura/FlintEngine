#pragma once
#include "Presentation/UI/UI.h"
#include <optional>

namespace FlintEngine::Editor
{
    class Docking
    {
        struct Node
        {
            std::vector<Node> m_children;
            std::vector<UI::Index> m_tabs;
            UI::Index m_active;
            si4 m_visible = 0;
            bool m_horizontal = false;
            sf4 m_ratio = 0.5f;
            UI::Rect m_bounds{}, m_divider{};
        };
        struct Tab
        {
            UI::Index m_panel;
            UI::Rect m_bounds;
            bool m_active;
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
            UI::Index m_target;
            Zone m_zone;
            UI::Rect m_preview;
        };

        UI::Index m_host, m_drag;
        bool m_floating = false;
        std::vector<UI::Index> m_panels;
        std::vector<UI::Index> m_detached;
        Node m_root, m_initial;
        std::vector<Tab> m_headers;
        std::vector<UI::Rect> m_dividers;
        Node* m_resize = nullptr;
        sf4 m_original = 0;
        si4 m_x = 0, m_y = 0;
        std::optional<Drop> m_drop;

        Node Build(const UI::Definition& source, UI::Tree& tree, UI::Index index, ui4 depth);
        bool Detached(UI::Index panel) const;
        si4 Measure(Node& node);
        void Place(Node& node, UI::Rect bounds, UI::Tree& tree);
        static Node* Find(Node& node, UI::Index panel);
        static Node* At(Node& node, si4 x, si4 y);
        static bool Remove(Node& node, UI::Index panel);
        void Commit();

    public:
        static constexpr si4 FloatingHeaderHeight = 36;
        static constexpr si4 FloatingTabWidth = 148;
        static constexpr si4 FloatingInset = 6;
        static constexpr si4 CaptionButtonWidth = 46;
        Docking(const UI::Definition& source, UI::Tree& tree);
        void Arrange(UI::Tree& tree, UI::Rect bounds);
        void Emit(UI::DrawCommandBuffer& buffer) const;
        bool Select(UI::Index panel);
        bool TabAt(si4 x, si4 y) const;
        std::vector<UI::Index> Panels() const;
        bool Begin(si4 x, si4 y);
        UI::Index Dragged() const;
        bool Detach(UI::Index panel);
        bool BeginReturn(UI::Index panel);
        bool HasDrop() const;
        void Restore(UI::Index panel);
        void Isolate(UI::Index panel);
        void Move(si4 x, si4 y);
        void End(bool cancel);
        bool Busy() const;
        std::optional<bool> HorizontalDivider(si4 x, si4 y);
        void Reset();
    };
}
