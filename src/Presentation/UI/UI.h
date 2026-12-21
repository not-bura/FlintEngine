#pragma once
#include "Domain/Color/Color.h"
#include "Domain/UTF8/UTF8Text.h"
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace FlintEngine::UI
{
    struct Rect
    {
        si4 x, y, width, height;
    };

    struct Index
    {
        ui4 value = ~ui4{};
        bool operator==(const Index&) const = default;
    };

    struct ElementHandle
    {
        Index index;
        ui8 generation = 0;
        bool operator==(const ElementHandle&) const = default;
    };

    struct StringId
    {
        ui4 value = 0;
    };

    struct Pixels
    {
        si4 value;
    };

    struct Percent
    {
        sf4 value;
    };

    struct Shadow
    {
        si4 x, y, blur;
        Color32 color;
    };

    struct ShadowId
    {
        ui4 value;
    };

    using Value = std::variant<bool, si4, sf4, Pixels, Percent, Color32, StringId, ShadowId>;

    struct Property
    {
        StringId name;
        Value value;
    };

    struct Element
    {
        Index parent;
        StringId type, id, text;
        ui4 classStart = 0, classCount = 0;
        ui4 propertyStart = 0, propertyCount = 0;
    };

    // NOTE: Store parents before children, in paint order.
    struct Definition
    {
        std::vector<UTF8Text> strings{ UTF8Text{} };
        std::vector<Element> elements;
        std::vector<StringId> classes;
        std::vector<Property> properties;
        std::vector<Shadow> shadows;

        StringId AddString(std::string text);
        std::string_view Get(StringId id) const;
    };

    struct Style
    {
        Color32 background{ 31, 35, 43, 255 };
        Color32 color{ 134, 207, 211, 255 };
        std::variant<std::monostate, Pixels, Percent> width, height;
        si4 PixelHeight(si4 fallback) const;
        si4 PixelWidth(si4 fallback) const;
        bool horizontal = false;
        bool enabled = true;
    };

    struct PaintStyle : Style
    {
        si4 radius = 0;
        std::optional<Shadow> shadow;
    };

    using Text = std::variant<StringId, std::shared_ptr<const UTF8Text>>;

    struct State
    {
        std::optional<Rect> placement;
        Style style;
        Text text;
        bool selected = false;
    };

    struct DrawRectangle
    {
        Rect bounds;
        Color32 color;
    };

    struct TextCommand
    {
        Rect bounds;
        Color32 color;
        Text text;
    };

    struct LabelOptions
    {
        size index;
        Rect clip;
        bool vertical;
    };

    struct Label : TextCommand
    {
        size before;
    };

    struct Corner
    {
        size index;
        si4 radius;
    };

    struct DropShadow
    {
        size index;
        Shadow shadow;
    };

    struct DrawCommandBuffer
    {
        std::shared_ptr<const Definition> source;
        std::vector<DrawRectangle> rectangles;
        std::vector<Label> labels;
        std::vector<LabelOptions> labelOptions;
        std::vector<Corner> corners;
        std::vector<DropShadow> shadows;
        size Count() const
        {
            return rectangles.size() + labels.size();
        }
        void Clear();
        void Append(DrawCommandBuffer&& other);
        void AddLabel(TextCommand label);
        void AddLabel(TextCommand label, Rect clip, bool vertical);
        void Add(Rect bounds, const PaintStyle& style, Text text = StringId{}, bool selected = false);
        void Add(Rect bounds, const Style& style, Text text = StringId{}, bool selected = false);
    };

    class Tree
    {
    private:
        struct Layout
        {
            Rect bounds{};
            si4 free = 0, flexible = 0, offset = 0;
        };

        std::shared_ptr<const Definition> m_source;
        ui8 m_generation;
        std::vector<State> m_states;
        std::vector<Corner> m_corners;
        std::vector<DropShadow> m_shadows;
        si4 Radius(size index) const;
        std::map<std::string_view, Index, std::less<>> m_ids;
        std::vector<bool> m_templates;
        std::vector<Layout> m_layouts;
        void ArrangeRange(Rect bounds, size first, size end);
        std::vector<Index> m_first, m_next;

    public:
        explicit Tree(std::shared_ptr<const Definition> source);
        Tree(const Tree&) = delete;
        Tree& operator=(const Tree&) = delete;

        ElementHandle Handle(Index index) const;
        State* Resolve(ElementHandle handle);
        Rect Bounds(Index index) const;
        Rect BoundsOf(std::string_view id) const;
        PaintStyle StyleOf(std::string_view id) const;
        void Arrange(Rect bounds);

        template<class PlaceChildren>
        void Arrange(Rect bounds, Index host, PlaceChildren place)
        {
            // NOTE: Parents precede descendants. Keep the layout cursors intact across both ranges.
            const auto _firstChild = static_cast<size>(host.value) + 1;
            if (_firstChild > m_states.size())
            {
                Arrange(bounds);
                return;
            }
            ArrangeRange(bounds, 0, _firstChild);
            place(Bounds(host));
            ArrangeRange(bounds, _firstChild, m_states.size());
        }
        ElementHandle HitTest(si4 x, si4 y) const;
        void Emit(DrawCommandBuffer& buffer) const;
    };
}
