#pragma once
#include "Domain/Collections/Span.hpp"

#include "Domain/Type.h"


namespace FTexture
{
    struct Info
    {
        ui4 width;
        ui4 height;
        ui4 mipCount;
        bool tiled;
    };

    // NOTE: Returns zero dimensions for invalid data.
    Info Inspect(FlintEngine::Span<const ui1> file);

    // NOTE: Supply tightly packed RGBA8 pixels for one level, disjoint from file.
    bool Decode(FlintEngine::Span<const ui1> file, FlintEngine::Span<ui4> pixels, ui4 mip = 0);
}
