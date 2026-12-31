#include "Domain/Type.h"
#include "Domain/Collections/Span.hpp"
#include "Domain/Std/Containers.h"
#include "Domain/Std/Core.h"
#include "Domain/Std/Math.h"
#include "Domain/Std/Memory.h"
#include "Domain/Std/Text.h"

#include "Presentation/Editor/EditorRenderer.h"
#include <cmath>

using namespace FlintEngine;
using namespace FlintEngine::Editor;

namespace
{
    class TestSurface final : public Surface
    {
    public:
        si4 uploads = 0;
        si4 frames = 0;

        void UpdateAtlas(si4 width, si4 height, Span<const Color32> pixels) override
        {
            if (pixels.size() == static_cast<::size>(width * height) && pixels.front().r == 255 &&
                pixels[1].r == 127)
            {
                ++uploads;
            }
        }

        bool Present(Span<const MaskVertex> vertices, Span<const ui4> indices) override
        {
            ++frames;
            if (frames == 4)
            {
                return vertices.size() == 24 && indices.size() == 60 && indices.back() == 23 &&
                    vertices.front().position.x == 88 && vertices.front().position.y == 0 &&
                    vertices[4].position.x == 100 && FlintStd::abs(vertices[4].position.y - 12) < 0.001f;
            }
            return vertices.size() == 8 && indices.size() == 12 && indices.back() == 7;
        }
    };

    class TestText final : public TextRasterizer
    {
    public:
        si4 calls = 0;

        TextMask Rasterize(UTF8StringView, si4) override
        {
            ++calls;
            return { 1, 1, false, { 127 } };
        }
    };
}

int main()
{
    auto _surface = FlintStd::make_unique<TestSurface>();
    auto _text = FlintStd::make_unique<TestText>();
    const auto& _gpu = *_surface;
    const auto& _font = *_text;
    EditorRenderer _renderer(FlintStd::move(_surface), FlintStd::move(_text));
    UI::DrawCommandBuffer _commands;
    _commands.source = FlintStd::make_shared<UI::Definition>();
    const UI::Rect _rect{ 0, 0, 100, 24 };
    _commands.rectangles.emplace_back(UI::DrawRectangle{ _rect, { 0, 0, 0, 255 } });
    _commands.AddLabel(
        UI::TextCommand{ _rect, { 255, 255, 255, 255 }, FlintStd::make_shared<const UTF8Text>("File") });
    if (!_renderer.Draw(_commands) || !_renderer.Draw(_commands))
    {
        return 1;
    }
    auto& _label = _commands.labels.back();
    _label.bounds = { 0, 0, 26, 100 };
    _commands.labelOptions.push_back({ 0, _label.bounds, true });
    if (!_renderer.Draw(_commands))
    {
        return 3;
    }
    _commands.corners.push_back({ 0, 90 });
    if (!_renderer.Draw(_commands))
    {
        return 4;
    }
    _commands.corners.clear();
    if (!_renderer.Draw(_commands))
    {
        return 5;
    }
    return _gpu.uploads == 1 && _gpu.frames == 5 && _font.calls == 1 ? 0 : 2;
}
