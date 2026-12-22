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


def begin(m, k=1.0):
    nn.init.kaiming_normal_(m.weight, a=0.125)
    nn.init.zeros_(m.bias)
    m.weight.data *= k


def soft2(x):
    """Twice the size, straight lines between the points, over the border too."""
    x = F.interpolate(F.pad(x, (1, 1, 1, 1), mode="circular"), scale_factor=2, mode="bilinear", align_corners=False)
    return x[:, :, 2:-2, 2:-2]


def bend(x):
    return F.leaky_relu(x, 0.125)


class Block(nn.Module):
    def __init__(self, c):
        super().__init__()
        self.a, self.b = conv(c, c), conv(c, c)
        begin(self.a), begin(self.b, 0.25)

    def forward(self, x):
        return x + self.b(bend(self.a(bend(x))))


class Reader(nn.Module):
    def __init__(self, c=(56, 64, 80, 96), up=(48, 24), deep=3):
        super().__init__()
        self.head = conv(3 + KINDS, c[0])
        self.enc = nn.ModuleList(nn.Sequential(*[Block(w) for _ in range(deep)]) for w in c)
        self.down = nn.ModuleList(conv(4 * a, b) for a, b in zip(c, c[1:]))
        self.rise = nn.ModuleList(conv(b, a, 1) for a, b in zip(c, c[1:]))
        self.dec = nn.ModuleList(nn.Sequential(*[Block(w) for _ in range(deep)]) for w in c[:-1])
        self.kind = conv(c[0], KINDS, 1)
        # What is drawn, coarse to fine: each size says what the one before left out.
        self.say1 = conv(c[0], OUT)
        self.to2, self.at2, self.say2 = conv(c[0], 4 * up[0]), Block(up[0]), conv(up[0], OUT)
        self.to4, self.at4, self.say4 = conv(up[0], 4 * up[1]), Block(up[1]), conv(up[1], OUT)
        self.last = conv(up[1], 4 * OUT)
        for m in (self.head, *self.down, *self.rise, self.to2, self.to4):
            begin(m)
        for m in (self.say1, self.say2, self.say4, self.last):
            begin(m, 0.1)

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
        said = self.say1(bend(x))
        x = self.at2(F.pixel_shuffle(self.to2(bend(x)), 2))
        said = soft2(said) + self.say2(bend(x))
        x = self.at4(F.pixel_shuffle(self.to4(bend(x)), 2))
        said = soft2(said) + self.say4(bend(x))
        x = soft2(said) + F.pixel_shuffle(self.last(bend(x)), 2)
        base = soft2(soft2(soft2(lab)))
        return torch.cat([base + x[:, :3] / LAB_GAIN(lab), 1 + x[:, 3:4] * 0.25, x[:, 4:5], 0.7 + x[:, 5:6] * 0.2, 0.3 + x[:, 6:7] * 0.5], 1), kind


def LAB_MID(t):
    return t.new_tensor([0.4, 0.0, 0.0])[None, :, None, None]


def LAB_GAIN(t):
    return t.new_tensor([5.0, 16.0, 16.0])[None, :, None, None]
