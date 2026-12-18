#include "Presentation/Editor/EditorRenderer.h"

using namespace FlintEngine;
using namespace FlintEngine::Editor;

namespace
{
    class TestSurface final : public Surface
    {
    public:
        si4 uploads = 0;
        si4 frames = 0;

        void UpdateAtlas(si4 width, si4 height, std::span<const Color32> pixels) override
        {
            if (pixels.size() == static_cast<size_t>(width * height) && pixels.front().r == 255 &&
                pixels[1].r == 127)
            {
                ++uploads;
            }
        }

        bool Present(std::span<const MaskVertex> vertices, std::span<const ui4> indices) override
        {
            ++frames;
            return vertices.size() == 8 && indices.size() == 12 && indices.back() == 7;
        }
    };

    class TestText final : public TextRasterizer
    {
    public:
        si4 calls = 0;

        TextMask Rasterize(std::string_view, si4) override
        {
            ++calls;
            return { 1, 1, false, { 127 } };
        }
    };
}

int main()
{
    auto _surface = std::make_unique<TestSurface>();
    auto _text = std::make_unique<TestText>();
    const auto& _gpu = *_surface;
    const auto& _font = *_text;
    EditorRenderer _renderer(std::move(_surface), std::move(_text));
    UI::DrawCommandBuffer _commands;
    _commands.source = std::make_shared<UI::Definition>();
    const UI::Rect _rect{ 0, 0, 100, 24 };
    _commands.commands.emplace_back(UI::DrawRectangle{ _rect, { 0, 0, 0, 255 } });
    _commands.commands.emplace_back(
        UI::TextCommand{ _rect, { 255, 255, 255, 255 }, std::make_shared<const UTF8Text>("File") });
    if (!_renderer.Draw(_commands) || !_renderer.Draw(_commands))
    {
        return 1;
    }
    auto& _label = std::get<UI::TextCommand>(_commands.commands.back());
    _label.bounds = { 0, 0, 26, 100 };
    _label.vertical = true;
    if (!_renderer.Draw(_commands))
    {
        return 3;
    }
    return _gpu.uploads == 1 && _gpu.frames == 3 && _font.calls == 1 ? 0 : 2;
}
