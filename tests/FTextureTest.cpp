#include "Domain/FTexture.h"
#include "Domain/Collections/Span.hpp"

#include <array>
#include <cstring>

int main()
{
    std::array<ui1, 32> _file = {
        'F', 'T', 'E', 'X', 2, 0, 2, 1, 5, 0, 3, 0, 2, 0, 2, 0,
        1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16
    };
    std::array<ui4, 15> _pixels{};
    if (!FTexture::Decode(_file, _pixels))
    {
        return 1;
    }
    for (::size i = 0; i < _pixels.size(); ++i)
    {
        const auto _index = (i / 5 % 2) * 2 + i % 5 % 2;
        if (std::memcmp(&_pixels[i], _file.data() + 16 + _index * 4, 4))
        {
            return 2;
        }
    }
    for (::size i = 0; i < _file.size(); ++i)
    {
        if (FTexture::Inspect(FlintEngine::Span(_file).first(i)).width)
        {
            return 3;
        }
    }
    if (FTexture::Decode(_file, FlintEngine::Span(_pixels).first(14)))
    {
        return 4;
    }
    _file[12] = 0;
    if (FTexture::Inspect(_file).width)
    {
        return 5;
    }

    std::array<ui1, 37> _levels = {
        'F', 'T', 'E', 'X', 2, 1, 255, 2, 2, 0, 1, 0,
        3, 11, 0, 0, 0, 1, 4, 0, 0, 0,
        1, 1, 2, 3, 4, 5, 6, 7, 8, 1, 0,
        9, 10, 11, 12
    };
    const auto _info = FTexture::Inspect(_levels);
    std::array<ui4, 2> _base{};
    std::array<ui4, 1> _small{};
    if (!_info.tiled || _info.mipCount != 2 || !FTexture::Decode(_levels, _base) ||
        std::memcmp(&_base[0], &_levels[27], 4) || std::memcmp(&_base[1], &_levels[23], 4) ||
        !FTexture::Decode(_levels, _small, 1) || std::memcmp(_small.data(), &_levels[33], 4) ||
        FTexture::Decode(_levels, _small, 2))
    {
        return 6;
    }
    for (::size i = 0; i < _levels.size(); ++i)
    {
        if (FTexture::Inspect(FlintEngine::Span(_levels).first(i)).width)
        {
            return 7;
        }
    }
    for (const auto i : { 4, 5, 7, 12, 16, 17, 31 })
    {
        const auto _saved = _levels[i];
        _levels[i] = 255;
        if (FTexture::Inspect(_levels).width || FTexture::Decode(_levels, _base))
        {
            return 8;
        }
        _levels[i] = _saved;
    }
    constexpr std::array<ui1, 30> EDGE_SIZE = {
        'F', 'T', 'E', 'X', 2, 1, 255, 1, 129, 0, 1, 0,
        1, 4, 0, 0, 0, 0, 4, 0, 0, 0,
        1, 2, 3, 4, 5, 6, 7, 8
    };
    std::array<ui4, 129> _row{};
    if (!FTexture::Decode(EDGE_SIZE, _row) || std::memcmp(&_row[127], &EDGE_SIZE[22], 4) ||
        std::memcmp(&_row[128], &EDGE_SIZE[26], 4))
    {
        return 10;
    }
    constexpr std::array<ui1, 17> OLD_FORMAT = { 'F', 'T', 'E', 'X', 1, 1, 0, 1, 0, 1, 0, 1, 0, 0, 0, 0, 255 };
    return FTexture::Inspect(OLD_FORMAT).width || FTexture::Decode(OLD_FORMAT, _small) ? 9 : 0;
}
