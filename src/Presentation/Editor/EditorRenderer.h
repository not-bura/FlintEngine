#pragma once
#include "Presentation/UI/UI.h"
#include "Domain/Graphics/MaskVertex.h"
#include <span>

namespace FlintEngine::Editor
{
    class Surface
    {
    public:
        virtual ~Surface() = default;
        virtual void UpdateAtlas(si4 width, si4 height, std::span<const Color32> pixels) = 0;
        virtual bool Present(std::span<const MaskVertex> vertices, std::span<const ui4> indices) = 0;
    };

    struct TextMask
    {
        si4 width, height;
        bool trimmed;
        std::vector<ui1> coverage;
    };

    class TextRasterizer
    {
    public:
        virtual ~TextRasterizer() = default;
        virtual TextMask Rasterize(std::string_view text, si4 limit) = 0;
    };

    class EditorRenderer
    {
    private:
        struct State;
        std::unique_ptr<State> m_state;

    public:
        EditorRenderer(std::unique_ptr<Surface> surface, std::unique_ptr<TextRasterizer> text);
        ~EditorRenderer();
        bool Draw(const UI::DrawCommandBuffer& buffer);
    };
}
