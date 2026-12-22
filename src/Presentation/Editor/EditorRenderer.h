#pragma once
#include "Domain/Std/Containers.h"
#include "Domain/Std/Memory.h"
#include "Domain/Std/Text.h"

#include "Presentation/UI/UI.h"
#include "Domain/Graphics/MaskVertex.h"
#include <span>

namespace FlintEngine::Editor
{
    class Surface
    {
    public:
        virtual ~Surface() = default;
        virtual void UpdateAtlas(si4 width, si4 height, FlintStd::span<const Color32> pixels) = 0;
        virtual bool Present(FlintStd::span<const MaskVertex> vertices, FlintStd::span<const ui4> indices) = 0;
    };

    struct TextMask
    {
        si4 width, height;
        bool trimmed;
        FlintEngine::List<ui1> coverage;
    };

    class TextRasterizer
    {
    public:
        virtual ~TextRasterizer() = default;
        virtual TextMask Rasterize(FlintStd::string_view text, si4 limit) = 0;
    };

    class EditorRenderer
    {
    private:
        struct State;
        FlintStd::unique_ptr<State> m_state;

    public:
        EditorRenderer(FlintStd::unique_ptr<Surface> surface, FlintStd::unique_ptr<TextRasterizer> text);
        ~EditorRenderer();
        bool Draw(const UI::DrawCommandBuffer& buffer);
    };
}
