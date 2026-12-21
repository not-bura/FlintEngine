#pragma once
#include "PackageStore.h"
#include "Presentation/UI/UI.h"
#include <algorithm>
#include <windows.h>

namespace FlintEngine::Editor
{
    struct PackageRemoval
    {
        HWND owner = nullptr;
        PackageStore::File root;
        std::string id, version;
        bool confirm = false;

        struct Layout
        {
            UI::Rect card, cancel, remove;
        };

        static Layout Arrange(UI::Rect area)
        {
            const auto _width = std::clamp(area.width - 24, 0, 440);
            const auto _height = std::clamp(area.height - 20, 0, 156);
            const auto _x = area.x + (area.width - _width) / 2;
            const auto _y = area.y + (area.height - _height) / 2;
            const auto _button = std::min(100, (_width - 36) / 2);
            const auto _right = _x + _width - 14;
            const auto _bottom = _y + _height - 44;
            return
            {
                { _x, _y, _width, _height },
                { _right - 2 * _button - 8, _bottom, _button, 30 },
                { _right - _button, _bottom, _button, 30 }
            };
        }

        void Emit(UI::DrawCommandBuffer& buffer, UI::Rect area) const
        {
            const auto _layout = Arrange(area);
            const auto& _card = _layout.card;
            const Color32 _surface{ 39, 46, 56, 255 }, _text{ 226, 232, 240, 255 };
            const Color32 _focus{ 122, 219, 229, 255 };
            const auto _draw = [&](UI::Rect bounds, Color32 background, Color32 color, std::string label)
            {
                UI::Style _style;
                _style.background = background;
                _style.color = color;
                buffer.Add(bounds, _style, UI::Text{ std::make_shared<const UTF8Text>(std::move(label)) });
            };
            _draw(area, { 10, 14, 20, 192 }, _text, "");
            if (_card.width < 160 || _card.height < 122)
            {
                _draw(area, _surface, _text, "Resize to confirm or press Esc to cancel");
                return;
            }
            _draw(_card, _surface, _text, "");
            const auto _line = [&](si4 y, Color32 color, std::string label)
            {
                _draw({ _card.x + 14, _card.y + y, _card.width - 28, 23 }, _surface, color, std::move(label));
            };
            _line(6, _text, "Remove from project?");
            _line(32, _focus, id + (version.empty() ? "" : "  " + version));
            if (_card.height >= 140)
            {
                _line(62, { 181, 194, 210, 255 }, version.empty() ? "The installed script file will be deleted." :
                      "Unused dependencies will also be removed.");
            }
            _draw(_layout.cancel, { 58, 70, 85, 255 }, confirm ? _text : _focus, confirm ? "Cancel" : "> Cancel");
            _draw(_layout.remove, { 134, 54, 63, 255 }, _text, confirm ? "> Remove" : "Remove");
        }

        void Handle(PackageStore& store, UI::Rect area, UINT message, WPARAM key, si4 x, si4 y, std::string& status)
        {
            if (!owner)
            {
                return;
            }
            if (message == WM_KEYDOWN && key == VK_ESCAPE)
            {
                owner = nullptr;
                return;
            }
            const auto _layout = Arrange(area);
            if (_layout.card.width < 160 || _layout.card.height < 122)
            {
                return;
            }
            if (message == WM_KEYDOWN)
            {
                if (key == VK_TAB || key == VK_LEFT || key == VK_RIGHT)
                {
                    confirm = key == VK_TAB ? !confirm : key == VK_RIGHT;
                    return;
                }
                if (key != VK_RETURN && key != VK_SPACE)
                {
                    return;
                }
            }
            else if (message == WM_LBUTTONDOWN)
            {
                const auto _inside = [&](UI::Rect rect)
                {
                    return x >= rect.x && x < rect.x + rect.width && y >= rect.y && y < rect.y + rect.height;
                };
                confirm = _inside(_layout.remove);
                if (!confirm && !_inside(_layout.cancel))
                {
                    return;
                }
            }
            else
            {
                return;
            }

            owner = nullptr;
            if (!confirm)
            {
                return;
            }

            store.Load();
            const auto* _item = store.Find(id, version);
            if (store.blocked || store.root != root || !_item || !_item->local ||
                !store.direct.contains(id) || store.direct.at(id) != version)
            {
                status = "Package changed. Review the current installation.";
                return;
            }
            try
            {
                store.Change(*_item, true);
                status = "Removed: " + id;
            }
            catch (const std::exception& error)
            {
                status = error.what();
            }
            catch (...)
            {
                status = "Could not remove package";
            }
        }
    };
}
