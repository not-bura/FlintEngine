#include "Domain/FTexture.h"
#include "Domain/Collections/Span.hpp"

#include <algorithm>
#include <cstring>

namespace
{
    constexpr ::size HEADER_SIZE = 12;
    constexpr ui4 TILE_SIZE = 128;

    enum Codec : ui1
    {
        Raw,
        Solid,
        Repeat,
        Palette,
        Indexed = 255
    };

    ui4 Read16(const ui1* data)
    {
        return data[0] | (data[1] << 8);
    }

    bool ProcessBlock(FlintEngine::Span<const ui1> data, ui1 codec, ui4 width, ui4 height, ui4* output, ui4 stride,
        bool inspect)
    {
        ui4 _w = width;
        ui4 _h = height;
        if (codec == Repeat)
        {
            if (data.size() < 4)
            {
                return false;
            }
            _w = Read16(data.data());
            _h = Read16(data.data() + 2);
            data = data.subspan(4);
        }
        else if (codec == Solid)
        {
            _w = _h = 1;
        }
        else if (codec == Palette)
        {
            if (data.empty())
            {
                return false;
            }
            const ui4 _count = data[0] + 1;
            const ::size _offset = 1 + 4 * _count;
            if (data.size() != _offset + width * height)
            {
                return false;
            }
            if (!output)
            {
                return !inspect || std::all_of(data.begin() + _offset, data.end(),
                    [_count](ui1 index) { return index < _count; });
            }

            const auto* _indices = data.data() + _offset;
            for (ui4 y = 0; y < height; ++y)
            {
                for (ui4 x = 0; x < width; ++x)
                {
                    const auto _index = *_indices++;
                    if (_index >= _count)
                    {
                        return false;
                    }
                    std::memcpy(output + y * stride + x, data.data() + 1 + 4 * _index, 4);
                }
            }
            return true;
        }
        else if (codec != Raw)
        {
            return false;
        }

        if (!_w || !_h || _w > width || _h > height || data.size() != 4 * _w * _h)
        {
            return false;
        }
        if (!output)
        {
            return true;
        }
        if (codec == Solid && width == stride)
        {
            ui4 _color;
            std::memcpy(&_color, data.data(), sizeof(_color));
            std::fill_n(output, width * height, _color);
            return true;
        }
        if (_w == stride && _h == height)
        {
            std::memcpy(output, data.data(), data.size());
            return true;
        }

        for (ui4 y = 0; y < height; ++y)
        {
            auto* _row = output + y * stride;
            if (y >= _h)
            {
                std::memcpy(_row, _row - _h * stride, width * 4);
                continue;
            }
            std::memcpy(_row, data.data() + y * _w * 4, _w * 4);
            for (ui4 filled = _w; filled < width; filled *= 2)
            {
                std::memcpy(_row + filled, _row, std::min(filled, width - filled) * 4);
            }
        }
        return true;
    }

    FTexture::Info Process(FlintEngine::Span<const ui1> file, FlintEngine::Span<ui4> pixels, ui4 mip, bool inspect)
    {
        if (file.size() < HEADER_SIZE || std::memcmp(file.data(), "FTEX", 4) != 0 ||
            file[4] != 2)
        {
            return {};
        }

        const auto* _dimensions = file.data() + 8;
        const ui4 _width = Read16(_dimensions);
        const ui4 _height = Read16(_dimensions + 2);
        const ui4 _levels = file[7];
        const bool _tiled = file[5] & 1;
        const bool _indexed = _tiled || _levels > 1;
        if (!_width || !_height || _width > 16384 || _height > 16384 ||
            mip >= _levels || _levels > 15 || (std::max(_width, _height) >> (_levels - 1)) == 0 ||
            file[5] > 1 || (file[6] == Indexed) != _indexed)
        {
            return {};
        }

        const ui4 _step = _tiled ? TILE_SIZE : 16384;
        ::size _offset = HEADER_SIZE;
        if (_indexed)
        {
            for (ui4 level = 0; level < _levels; ++level)
            {
                const ui4 _cols = 1 + (std::max(1u, _width >> level) - 1) / _step;
                const ui4 _rows = 1 + (std::max(1u, _height >> level) - 1) / _step;
                _offset += 5 * _cols * _rows;
            }
            if (_offset > file.size())
            {
                return {};
            }
        }

        ::size _entry = HEADER_SIZE;
        for (ui4 level = 0; level < _levels; ++level)
        {
            const auto _w = std::max(1u, _width >> level);
            const auto _h = std::max(1u, _height >> level);
            const bool _write = !inspect && level == mip;
            if (_write && pixels.size() != _w * _h)
            {
                return {};
            }
            for (ui4 y = 0; y < _h; y += _step)
            {
                for (ui4 x = 0; x < _w; x += _step)
                {
                    ui1 _codec = file[6];
                    ::size _length = file.size() - _offset;
                    if (_indexed)
                    {
                        const auto* _record = file.data() + _entry;
                        _codec = _record[0];
                        _length = Read16(_record + 1) | (Read16(_record + 3) << 16);
                        _entry += 5;
                    }
                    if (_length > file.size() - _offset)
                    {
                        return {};
                    }

                    auto* _output = _write ? pixels.data() + y * _w + x : nullptr;
                    if (!ProcessBlock(file.subspan(_offset, _length), _codec, std::min(_step, _w - x),
                        std::min(_step, _h - y), _output, _w, inspect))
                    {
                        return {};
                    }
                    _offset += _length;
                }
            }
        }
        if (_offset != file.size())
        {
            return {};
        }
        return { _width, _height, _levels, _tiled };
    }
}

FTexture::Info FTexture::Inspect(FlintEngine::Span<const ui1> file)
{
    return Process(file, {}, 0, true);
}

bool FTexture::Decode(FlintEngine::Span<const ui1> file, FlintEngine::Span<ui4> pixels, ui4 mip)
{
    return Process(file, pixels, mip, false).width != 0;
}
