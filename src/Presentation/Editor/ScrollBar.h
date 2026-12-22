#pragma once
#include "Domain/Std/Algorithm.h"
#include "Domain/Std/Containers.h"

#include "Presentation/UI/UI.h"
#include <algorithm>

namespace FlintEngine::Editor
{
    struct ScrollBar
    {
        static constexpr si4 Width = 10;
        UI::Rect track, thumb;
        si4 first, range;

        bool Contains(si4 x, si4 y) const
        {
            return x >= track.x && x < track.x + track.width && y >= track.y && y < track.y + track.height;
        }

        si4 Row(si4 top) const
        {
            const auto _travel = track.height - thumb.height;
            const auto _offset = FlintStd::clamp(top - track.y, 0, _travel);
            return static_cast<si4>((static_cast<si8>(_offset) * range + _travel / 2) / _travel);
        }

        static si4 Emit(UI::DrawCommandBuffer& buffer, const UI::Tree& tree, FlintEngine::List<ScrollBar>* bars,
                        UI::Rect bounds, size capacity, size count, size first)
        {
            if (!capacity || count <= capacity || bounds.width <= Width || bounds.height < 2)
            {
                return 0;
            }
            bounds.x += bounds.width - Width;
            bounds.width = Width;
            const auto _height =
                FlintStd::min(bounds.height - 1, FlintStd::max(16, static_cast<si4>(bounds.height * capacity / count)));
            const auto _offset = static_cast<si4>((bounds.height - _height) * first / (count - capacity));
            const UI::Rect _thumb{ bounds.x + 2, bounds.y + _offset, Width - 4, _height };
            buffer.Add(bounds, tree.StyleOf("menubar"));
            buffer.Add(_thumb, tree.StyleOf("historyThumb"));
            if (bars)
            {
                bars->push_back({ bounds, _thumb, static_cast<si4>(first), static_cast<si4>(count - capacity) });
            }
            return Width;
        }
    };
}
