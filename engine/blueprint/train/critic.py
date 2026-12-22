"""The critic: the second half of the reader's training. Measured by distance alone, the reader draws
the average of all it could be, which is soft. The critic learns to tell a painted surface from a
read one, a patch at a time, and the reader learns to pass: crisp edges, grain with a grain's look.
Both sides of what it sees come from the painter. It is thrown away after training.

ge:summary The patch critic that teaches the reader to draw crisply; training only
ge:keywords critic adversarial patch discriminator crisp sharp trainer reader pytorch
ge:skill textures
ge:test tests/blueprint_reader_test.cpp
"""
import torch
import torch.nn as nn
import torch.nn.functional as F
from torch.nn.utils.parametrizations import spectral_norm

SEES = 3 + 1 + 2 + 2 + 3  # colour, light, normal, rough and metal, and the small picture under it


class Critic(nn.Module):
    def __init__(self, c=(32, 64, 128, 128)):
        super().__init__()
        layers, last = [], SEES
        for i, n in enumerate(c):
            layers.append(spectral_norm(nn.Conv2d(last, n, 4, 2, 1)))
            last = n
        self.steps = nn.ModuleList(layers)
        self.say = spectral_norm(nn.Conv2d(last, 1, 3, 1, 1))

    def forward(self, x):
        seen = []
        for s in self.steps:
            x = F.leaky_relu(s(x), 0.2)
            seen.append(x)
        return self.say(x), seen


def seen_by(maps, small, normal_of, corner, side):
    """The maps (colour 3, light, height, rough, metal) as the critic is shown them, one crop."""
    y, x = corner
    under = F.interpolate(small, scale_factor=maps.shape[-1] // small.shape[-1], mode="nearest")
    all_of = torch.cat([maps[:, :3] * 4, maps[:, 3:4], 1.5 * normal_of(maps[:, 4:5]), maps[:, 5:7], under * 4], 1)
    return all_of[:, :, y : y + side, x : x + side]


def critic_loss(critic, real, fake):
    return F.relu(1 - critic(real)[0]).mean() + F.relu(1 + critic(fake)[0]).mean()


def reader_loss(critic, real, fake):
    """How far the reader is from passing, and how unlike the truth its maps look to the critic."""
    with torch.no_grad():
        want = critic(real)[1]
    said, got = critic(fake)
    return -said.mean(), sum((a - b).abs().mean() for a, b in zip(got, want)) / len(want)
