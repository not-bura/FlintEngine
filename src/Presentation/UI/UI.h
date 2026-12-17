#pragma once
#include "Domain/Color/Color.h"
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace FlintEngine::UI
{
    struct Rect
    {
        si4 m_x, m_y, m_width, m_height;
    };

    struct Index
    {
        ui4 m_value = ~ui4{};
        bool operator==(const Index&) const = default;
    };

    struct ElementHandle
    {
        Index m_index;
        ui8 m_generation = 0;
        bool operator==(const ElementHandle&) const = default;
    };

    struct StringId
    {
        ui4 m_value = 0;
    };

    struct Pixels
    {
        si4 m_value;
    };

    struct Percent
    {
        sf4 m_value;
    };

    using Value = std::variant<bool, si4, sf4, Pixels, Percent, Color32, StringId>;

    struct Property
    {
        StringId m_name;
        Value m_value;
    };

    struct Element
    {
        Index m_parent;
        StringId m_type, m_id, m_text;
        ui4 m_classStart = 0, m_classCount = 0;
        ui4 m_propertyStart = 0, m_propertyCount = 0;
    };

    // NOTE: Store parents before children, in paint order.
    struct Definition
    {
        std::vector<std::string> m_strings{ "" };
        std::vector<Element> m_elements;
        std::vector<StringId> m_classes;
        std::vector<Property> m_properties;

        StringId AddString(std::string text);
        const std::string& Get(StringId id) const;
    };

    struct Style
    {
        Color32 m_background{ 31, 35, 43, 255 };
        Color32 m_color{ 134, 207, 211, 255 };
        std::variant<std::monostate, Pixels, Percent> m_width, m_height;
        bool m_horizontal = false;
        bool m_enabled = true;
    };

    using Text = std::variant<StringId, std::shared_ptr<const std::string>>;

    struct State
    {
        std::optional<Rect> m_placement;
        Style m_style;
        Text m_text;
        bool m_selected = false;
    };

    struct DrawRectangle
    {
        Rect m_bounds;
        Color32 m_color;
    };

    struct TextCommand
    {
        Rect m_bounds;
        Color32 m_color;
        Text m_text;
    };

    using DrawCommand = std::variant<DrawRectangle, TextCommand>;

    struct DrawCommandBuffer
    {
        std::shared_ptr<const Definition> m_source;
        std::vector<DrawCommand> m_commands;
    };

    class Tree
    {
        struct Layout
        {
            Rect m_bounds{};
            si4 m_free = 0, m_flexible = 0, m_offset = 0;
        };

        std::shared_ptr<const Definition> m_source;
        ui8 m_generation;
        std::vector<State> m_states;
        std::vector<Layout> m_layouts;
        std::vector<Index> m_first, m_next;

    public:
        explicit Tree(std::shared_ptr<const Definition> source);
        Tree(const Tree&) = delete;
        Tree& operator=(const Tree&) = delete;

        ElementHandle Handle(Index index) const;
        State* Resolve(ElementHandle handle);
        Rect Bounds(Index index) const;
        void Arrange(Rect bounds);
        ElementHandle HitTest(si4 x, si4 y) const;
        void Emit(DrawCommandBuffer& buffer) const;
    };
}
