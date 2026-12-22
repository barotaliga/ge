# A picture as the smallest PNG this can make of it, handed to Blender as a file's own bytes: the
# exporter then writes those bytes into the model instead of packing the picture again, larger.
#
# ge:summary Writes an 8-bit RGB PNG tightly and hands it to Blender so the exporter keeps its bytes
# ge:keywords png encode compress picture texture glb size blender builder
# ge:skill assets textures

import os
import struct
import tempfile
import zlib

import numpy as np


def png(rows):
    """An 8-bit RGB picture (height x width x 3, row 0 at the top) as a PNG's bytes. Each row takes
    the filter that leaves the least behind."""
    h, w, _ = rows.shape
    x = rows.astype(np.int16)
    left, up, corner = (np.zeros_like(x) for _ in range(3))
    left[:, 1:], up[1:], corner[1:, 1:] = x[:, :-1], x[:-1], x[:-1, :-1]
    guess = left + up - corner
    a, b, c = np.abs(guess - left), np.abs(guess - up), np.abs(guess - corner)
    paeth = np.where((a <= b) & (a <= c), left, np.where(b <= c, up, corner))
    tried = np.stack([(x - g) & 255 for g in (np.zeros_like(x), left, up, (left + up) // 2, paeth)]).astype(np.uint8)
    cost = np.minimum(tried, 256 - tried.astype(np.int16)).reshape(5, h, -1).sum(2)
    best = cost.argmin(0)
    lines = np.concatenate([best[:, None].astype(np.uint8), tried[best, np.arange(h)].reshape(h, -1)], 1)

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    head = struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)
    pack = zlib.compressobj(9, zlib.DEFLATED, 15, 9, zlib.Z_FILTERED)
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", head) + chunk(b"IDAT", pack.compress(lines.tobytes()) + pack.flush()) + chunk(b"IEND", b"")


def picture(name, pixels, colour):
    """`pixels` (row 0 at the bottom) as a Blender image that carries its own PNG. `colour`: sRGB,
    else plain numbers."""
    import bpy

    with tempfile.TemporaryDirectory() as at:
        path = os.path.join(at, name + ".png")
        with open(path, "wb") as f:
            f.write(png(pixels[::-1]))
        image = bpy.data.images.load(path)
        image.name = name
        image.colorspace_settings.name = "sRGB" if colour else "Non-Color"
        image.pack()
    return image
