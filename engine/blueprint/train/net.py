"""The reader's network, as the trainer sees it. engine/blueprint/reader.cpp runs the same layers.

ge:summary The blueprint reader's network in PyTorch: a wrapping U-Net, one texel to 8x8 points
ge:keywords reader network unet train pytorch wrap circular pixel-shuffle blueprint
ge:skill textures
ge:test tests/blueprint_reader_test.cpp
"""
import torch
import torch.nn as nn
import torch.nn.functional as F

KINDS = 11  # engine/blueprint/material.hpp
OUT = 7  # lit L, a, b; light; height; rough; metal


def conv(i, o, k=3, stride=1):
    return nn.Conv2d(i, o, k, stride, k // 2, padding_mode="circular" if k > 1 else "zeros")


class Block(nn.Module):
    def __init__(self, c):
        super().__init__()
        self.a, self.b = conv(c, c), conv(c, c)

    def forward(self, x):
        return x + self.b(F.relu(self.a(F.relu(x))))


class Reader(nn.Module):
    def __init__(self, c=(48, 64, 96, 128), up=(48, 24), deep=2):
        super().__init__()
        self.head = conv(3 + KINDS, c[0])
        self.enc = nn.ModuleList(nn.Sequential(*[Block(w) for _ in range(deep)]) for w in c)
        self.down = nn.ModuleList(conv(4 * a, b) for a, b in zip(c, c[1:]))
        self.rise = nn.ModuleList(conv(b, a, 1) for a, b in zip(c, c[1:]))
        self.dec = nn.ModuleList(nn.Sequential(*[Block(w) for _ in range(deep)]) for w in c[:-1])
        self.kind = conv(c[0], KINDS, 1)
        self.to2, self.at2 = conv(c[0], 4 * up[0]), Block(up[0])
        self.to4, self.at4 = conv(up[0], 4 * up[1]), Block(up[1])
        self.last = conv(up[1], 4 * OUT)

    def forward(self, lab, hint):
        """lab: n,3,h,w; hint: n,KINDS (one of them 1, or all 0). Sides divide by 8."""
        h = hint[:, :, None, None].expand(-1, -1, *lab.shape[2:])
        x = self.head(torch.cat([(lab - LAB_MID(lab)) * LAB_GAIN(lab), h], 1))
        kept = []
        for i, enc in enumerate(self.enc):
            x = enc(x)
            if i + 1 < len(self.enc):
                kept.append(x)
                x = self.down[i](F.pixel_unshuffle(x, 2))
        for i in reversed(range(len(self.dec))):
            x = self.dec[i](kept[i] + F.interpolate(self.rise[i](x), scale_factor=2, mode="nearest"))
        kind = self.kind(x)
        x = self.at2(F.pixel_shuffle(self.to2(F.relu(x)), 2))
        x = self.at4(F.pixel_shuffle(self.to4(F.relu(x)), 2))
        x = F.pixel_shuffle(self.last(F.relu(x)), 2)
        base = F.interpolate(lab, scale_factor=8, mode="nearest")
        return torch.cat([base + x[:, :3] / LAB_GAIN(lab), 1 + x[:, 3:4] * 0.25, x[:, 4:5], 0.7 + x[:, 5:6] * 0.2, 0.3 + x[:, 6:7] * 0.5], 1), kind


def LAB_MID(t):
    return t.new_tensor([0.4, 0.0, 0.0])[None, :, None, None]


def LAB_GAIN(t):
    return t.new_tensor([5.0, 16.0, 16.0])[None, :, None, None]
