"""Writes a trained reader as the weights file the engine builds in.

    python3 engine/blueprint/train/export.py ~/blueprint-reader/last.pt engine/blueprint/reader.weights

GEBR, a version, the network's shape, then each layer: its sizes and, for each output channel, a bias
and a scale (float32) and its weights in a byte each. Little-endian.

ge:summary A checkpoint of the blueprint reader into the byte-a-weight file the engine embeds
ge:keywords export weights int8 reader checkpoint blueprint train
ge:skill textures
ge:test tests/blueprint_reader_test.cpp
"""
import struct
import sys

import numpy as np
import torch

state = torch.load(sys.argv[1], map_location="cpu", weights_only=True)
shape, mean = state["shape"], state["mean"]
names = [n[: -len(".weight")] for n in mean if n.endswith(".weight")]
assert len(shape["c"]) == 4 and len(shape["up"]) == 2
out = b"GEBR" + struct.pack("<9H", 1, *shape["c"], *shape["up"], shape["deep"], len(names))
for n in names:
    w, b = mean[n + ".weight"].numpy(), mean[n + ".bias"].numpy()
    out += struct.pack("<3H", w.shape[1], w.shape[0], w.shape[2])
    for o in range(len(w)):
        scale = max(float(np.abs(w[o]).max()) / 127, 1e-12)
        out += struct.pack("<2f", b[o], scale) + np.rint(w[o] / scale).astype(np.int8).tobytes()
open(sys.argv[2], "wb").write(out)
print(f"{sys.argv[2]}: step {state['step']}, {len(names)} layers, {len(out)} bytes")
