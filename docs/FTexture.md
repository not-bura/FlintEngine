# FTexture (.ftexture)

FlintCore and the converter support only .ftexture version 2.
See the [research roadmap](FTextureRoadmap.md) for future experiments.

```sh
python -m pip install numpy imagecodecs
python tools/ftexture.py input.png
python tools/ftexture.py input.png tiled.ftexture --tiled --mip half.png --mip quarter.png
```

The first example creates input.ftexture. Existing files are never overwritten.
Supply 8-bit RGB or RGBA PNGs. RGB gets alpha 255. Transparent RGB is preserved.
There is no color conversion or profile storage. Supply prefiltered mip images
in decreasing resolution. Each dimension halves with floor rounding, minimum 1.
Stop at or before 1 × 1. Tiling can reduce size for locally simple images but
adds overhead for uniform or noisy images.

## Reader

Link FlintCore and include `Domain/FTexture.h`. Pass the complete file as a
byte span to `FTexture::Inspect(file)`. This validates all levels including
palette indices. Reject zero width. For level i below mipCount, allocate
max(1, width >> i) × max(1, height >> i) ui4 elements within your memory budget.
Call `FTexture::Decode(file, pixels, i)` with disjoint output. The default
level is zero. Output is tightly packed, top-down RGBA8 in memory order.
Decode checks table bounds and the selected level. Discard output on failure.
There is no checksum. File I/O and GPU upload are caller responsibilities.

## Version 2 layout

All multibyte fields are little endian. No padding, arbitrary boxes or trailing bytes.

| Offset | Bytes | Meaning |
|---|---|---|
| 0 | 4 | ASCII FTEX |
| 4 | 1 | Version 2 |
| 5 | 1 | Bit 0 enables 128 × 128 tiles. Other bits must be zero |
| 6 | 1 | Codec ID or 255 for indexed data |
| 7 | 1 | Level count including base |
| 8 | 2 | Width, 1–16384 |
| 10 | 2 | Height, 1–16384 |

A single untiled level stores its payload immediately after the header.
With tiling or multiple levels, codec 255 is mandatory. One combined table
precedes all payloads. Each record holds a one-byte codec and four-byte payload
length. Records and payloads follow the same order, starting with level zero,
then row-major tiles within each level. Untiled levels have one record each.
Edge tiles use their actual clipped dimensions.

| ID | Payload |
|---|---|
| 0 | Raw RGBA8 |
| 1 | One RGBA8 color filling the block |
| 2 | Two uint16 pattern dimensions followed by raw RGBA8 pattern pixels, repeated from the top left and clipped |
| 3 | One byte for color count minus one, RGBA8 palette, then one byte per pixel indexing the palette |

The encoder searches exact divisor periods and tries palettes on blocks up to
one megapixel. A complex image can cost four bytes per pixel plus overhead.
No JPEG XL performance advantage is assumed.
