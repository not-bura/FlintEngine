"""Convert 8-bit RGB or RGBA PNGs to lossless .ftexture files."""
import argparse
import struct
from pathlib import Path

import imagecodecs
import numpy as np


def period(image, axis):
    length = image.shape[axis]
    rows = image.swapaxes(0, axis)
    for step in range(1, length):
        if length % step == 0 and np.array_equal(rows[step:], rows[:-step]):
            return step
    return length


def block(image):
    height, width = image.shape[:2]
    h = period(image, 0)
    w = period(image[:h], 1)
    if h == w == 1:
        return 1, image[0, 0].tobytes()
    repeat_size = 4 + 4 * w * h
    best_size = min(image.nbytes, repeat_size)

    # Bound sorting scratch space and skip high-color blocks early.
    if width * height <= 1024 * 1024 and width * height + 9 < best_size:
        pixels = np.ascontiguousarray(image).view("<u4").reshape(-1)
        if np.unique(pixels[:4096]).size <= 256:
            colors, indices = np.unique(pixels, return_inverse=True)
            if colors.size <= 256 and 1 + colors.nbytes + indices.size < best_size:
                return 3, bytes([colors.size - 1]) + colors.tobytes() + indices.astype("u1").tobytes()
    if repeat_size < image.nbytes:
        return 2, struct.pack("<HH", w, h) + image[:h, :w].tobytes()
    return 0, image.tobytes()


def encode(image, mips=(), tiled=False):
    levels = [image, *mips]
    blocks = []
    for level, source in enumerate(levels):
        if source.dtype != np.uint8 or source.ndim != 3 or source.shape[2] not in (3, 4):
            raise ValueError("Expected 8-bit RGB or RGBA")
        h, w, channels = source.shape
        if not level:
            height, width = h, w
            if not (1 <= width <= 16384 and 1 <= height <= 16384):
                raise ValueError("Dimensions must be between 1 and 16384")
        elif level >= max(width, height).bit_length() or (h, w) != (
            max(1, height >> level), max(1, width >> level)
        ):
            raise ValueError(f"Invalid dimensions for mip {level}")
        if channels == 3:
            source = np.pad(source, ((0, 0), (0, 0), (0, 1)), constant_values=255)
        step = 128 if tiled else max(w, h)
        for y in range(0, h, step):
            for x in range(0, w, step):
                blocks.append(block(source[y:y + step, x:x + step]))

    indexed = tiled or len(levels) > 1
    codec = 255 if indexed else blocks[0][0]
    header = struct.pack("<4s4B2H", b"FTEX", 2, tiled, codec, len(levels), width, height)
    table = b"".join(struct.pack("<BI", mode, len(data)) for mode, data in blocks) if indexed else b""
    return b"".join([header, table, *(data for _, data in blocks)])


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path, nargs="?")
    parser.add_argument("--mip", type=Path, action="append", default=[], help="Next smaller PNG level")
    parser.add_argument("--tiled", action="store_true", help="Encode independent 128x128 tiles")
    args = parser.parse_args()
    target = args.output or args.source.with_suffix(".ftexture")
    if target.suffix.lower() != ".ftexture":
        parser.error("Output must have the .ftexture extension")
    images = [imagecodecs.png_decode(path.read_bytes()) for path in [args.source, *args.mip]]
    data = encode(images[0], images[1:], args.tiled)
    with target.open("xb") as output:
        output.write(data)
