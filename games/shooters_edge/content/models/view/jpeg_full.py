# A baked picture packed as a JPEG whose colour keeps every texel of its own (4:4:4), which Blender's
# writer cannot do (it halves the two colour planes): a normal map or the surface's three channels
# smear into each other when they are halved. Baseline, the tables the format's standard prints;
# numpy only, the same bytes from the same picture. A picture twice as wide and as tall as before
# weighs less this way than the small one did as a PNG.
#
# ge:summary Packs a baked picture as a baseline 4:4:4 JPEG, numpy only, for the held weapons' builders
# ge:keywords jpeg encode_jpeg pack baked picture normal-map surface 444 huffman dct numpy builder
# ge:skill held-weapons assets
import struct

import numpy as np

LUMA = (16, 11, 10, 16, 24, 40, 51, 61, 12, 12, 14, 19, 26, 58, 60, 55, 14, 13, 16, 24, 40, 57, 69, 56,
        14, 17, 22, 29, 51, 87, 80, 62, 18, 22, 37, 56, 68, 109, 103, 77, 24, 35, 55, 64, 81, 104, 113,
        92, 49, 64, 78, 87, 103, 121, 120, 101, 72, 92, 95, 98, 112, 100, 103, 99)
CHROMA = (17, 18, 24, 47, 99, 99, 99, 99, 18, 21, 26, 66, 99, 99, 99, 99, 24, 26, 56, 99, 99, 99, 99, 99,
          47, 66, 99, 99, 99, 99, 99, 99) + (99,) * 32


def _zigzag():
    """The order an 8 x 8 block's coefficients are written in: diagonal by diagonal, back and forth."""
    cells = [(r, c) for r in range(8) for c in range(8)]
    cells.sort(key=lambda rc: (rc[0] + rc[1], rc[0] if (rc[0] + rc[1]) % 2 else rc[1]))
    return np.array([r * 8 + c for r, c in cells])


def _huffman(freq):
    """A code of at most 16 bits for the symbols used (`freq`: how often each of the 256 comes):
    (counts by length, the symbols shortest first, code by symbol, length by symbol)."""
    import heapq
    heap = [(int(f), s, (s,)) for s, f in enumerate(freq) if f > 0]
    heap.append((0, 256, (256,)))  # holds the code of all ones, which the format forbids
    size = dict.fromkeys(range(257), 0)
    heapq.heapify(heap)
    tie = 257
    while len(heap) > 1:
        a, b = heapq.heappop(heap), heapq.heappop(heap)
        for s in a[2] + b[2]:
            size[s] += 1
        heapq.heappush(heap, (a[0] + b[0], tie, a[2] + b[2]))
        tie += 1
    bits = [0] * 64
    for s in size.values():
        bits[s] += s > 0
    for n in range(63, 16, -1):  # too long: a pair moves up beside a shorter one's split
        while bits[n] > 0:
            j = n - 2
            while bits[j] == 0:
                j -= 1
            bits[n] -= 2
            bits[n - 1] += 1
            bits[j + 1] += 2
            bits[j] -= 1
    n = 16
    while bits[n] == 0:
        n -= 1
    bits[n] -= 1
    counts = bits[1:17]
    symbols = sorted((s for s in range(256) if size[s]), key=lambda s: (size[s], s))
    code, length = np.zeros(256, np.int64), np.zeros(256, np.int64)
    value, at = 0, 0
    for n in range(16):
        for _ in range(counts[n]):
            code[symbols[at]], length[symbols[at]] = value, n + 1
            value, at = value + 1, at + 1
        value <<= 1
    return counts, symbols, code, length


def _width(v):
    """How many bits hold |v|."""
    return np.ceil(np.log2(np.abs(v) + 1.0)).astype(np.int64)


def encode(rgb, quality):
    """`rgb` (height x width x 3, 8-bit, the top row first) as a JPEG's bytes."""
    h, w = rgb.shape[:2]
    x = np.pad(rgb, ((0, -h % 8), (0, -w % 8), (0, 0)), mode="edge").astype(np.float32)
    r, g, b = x[..., 0], x[..., 1], x[..., 2]
    planes = (0.299 * r + 0.587 * g + 0.114 * b - 128.0,
              -0.168736 * r - 0.331264 * g + 0.5 * b, 0.5 * r - 0.418688 * g - 0.081312 * b)
    k = np.arange(8)
    dct = np.sqrt(0.25) * np.cos((2 * k[None, :] + 1) * k[:, None] * np.pi / 16)
    dct[0] *= np.sqrt(0.5)
    scale = 5000 / quality if quality < 50 else 200 - 2 * quality
    tables = [np.clip((np.array(t) * scale + 50) // 100, 1, 255).astype(np.int64) for t in (LUMA, CHROMA)]
    order = _zigzag()
    rows, cols = x.shape[0] // 8, x.shape[1] // 8
    blocks = []
    for p, plane in enumerate(planes):
        cut = plane.reshape(rows, 8, cols, 8).transpose(0, 2, 1, 3).reshape(-1, 8, 8)
        freq = np.einsum("ij,njk,lk->nil", dct, cut, dct, optimize=True).reshape(-1, 64)
        blocks.append(np.rint(freq / tables[min(p, 1)]).astype(np.int64)[:, order])
    # Every token in the order the file holds them: block by block, luma, then the two colours.
    tokens = [[], []]  # by table (luma, chroma): (key, symbol, extra bits, their value), DC and AC apart
    for p, q in enumerate(blocks):
        n = len(q)
        key = (np.arange(n) * 3 + p) * 256
        dc = np.diff(q[:, 0], prepend=0)
        size = _width(dc)
        out = tokens[min(p, 1)]
        out.append(("dc", key, size, size, np.where(dc < 0, dc + (1 << size) - 1, dc)))
        at, col = np.nonzero(q[:, 1:])
        col = col + 1
        v = q[at, col]
        first = np.r_[True, at[1:] != at[:-1]]
        run = col - np.where(first, 0, np.r_[0, col[:-1]]) - 1
        size = _width(v)
        out.append(("ac", key[at] + col * 3 + 2, (run % 16) * 16 + size, size,
                    np.where(v < 0, v + (1 << size) - 1, v)))
        skips = np.repeat(np.arange(len(at)), run // 16)
        none = np.zeros(len(skips), np.int64)
        out.append(("ac", key[at[skips]] + col[skips] * 3 + 1, none + 0xF0, none, none))
        last = np.zeros(n, np.int64)
        np.maximum.at(last, at, col)
        end = np.nonzero(last < 63)[0]
        none = np.zeros(len(end), np.int64)
        out.append(("ac", key[end] + 255, none, none, none))
    keys, values, lengths, heads = [], [], [], b""
    for t in (0, 1):
        for cls, kind in ((0, "dc"), (1, "ac")):
            mine = [x for x in tokens[t] if x[0] == kind]
            freq = np.bincount(np.concatenate([x[2] for x in mine]), minlength=256)
            counts, symbols, code, length = _huffman(freq)
            body = bytes([cls * 16 + t]) + bytes(counts) + bytes(symbols)
            heads += b"\xff\xc4" + struct.pack(">H", len(body) + 2) + body
            for _, key, sym, extra, value in mine:
                keys.append(key)
                values.append((code[sym] << extra) | value)
                lengths.append(length[sym] + extra)
    turn = np.argsort(np.concatenate(keys), kind="stable")
    values, lengths = np.concatenate(values)[turn], np.concatenate(lengths)[turn]
    ends = np.cumsum(lengths)
    total = int(ends[-1])
    place = np.repeat(ends, lengths) - np.arange(total) - 1
    bits = ((np.repeat(values, lengths) >> place) & 1).astype(np.uint8)
    stream = np.packbits(np.r_[bits, np.ones(-total % 8, np.uint8)])
    stream = np.insert(stream, np.nonzero(stream == 255)[0] + 1, 0).tobytes()
    out = b"\xff\xd8\xff\xe0" + struct.pack(">H", 16) + b"JFIF\0\1\1\0\0\1\0\1\0\0"
    for t, table in enumerate(tables):
        out += b"\xff\xdb" + struct.pack(">HB", 67, t) + bytes(table[order].astype(np.uint8))
    out += b"\xff\xc0" + struct.pack(">HBHHB", 17, 8, h, w, 3) + bytes(
        (1, 0x11, 0, 2, 0x11, 1, 3, 0x11, 1))
    out += heads + b"\xff\xda" + struct.pack(">HB", 12, 3) + bytes((1, 0x00, 2, 0x11, 3, 0x11, 0, 63, 0))
    return out + stream + b"\xff\xd9"
