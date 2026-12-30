#pragma once

#include "Domain/Type.h"

#include <span>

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
    Info Inspect(std::span<const ui1> file);

    // NOTE: Supply tightly packed RGBA8 pixels for one level, disjoint from file.
    bool Decode(std::span<const ui1> file, std::span<ui4> pixels, ui4 mip = 0);
}
