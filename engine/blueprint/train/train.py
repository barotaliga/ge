"""Trains the blueprint reader on textures the painter invents. Offline; ships in no game.

    python3 engine/blueprint/train/train.py --out=~/blueprint-reader --minutes=600

Needs PyTorch and NumPy and a C++20 compiler. It compiles the painter (C++) into a library in --out,
paints textures on every core for as long as it runs, and trains on them with whatever the machine
has (Metal, CUDA or the CPU). Nothing else goes in: no texture of a game and no photograph. It
writes --out/last.pt every few minutes and goes on from it when started again. With --critic the
run goes against the critic (critic.py), which is what makes the drawing crisp: give it its own --out
and --begin it from the last.pt of a run that has learned the plain way.

What the log shows: `plain`, how far the colour is from the truth against plain enlarging (it must
fall below 1 and go on falling), and `alike`, how like the true slopes the bumps are (1 the same). If
`plain` stays at 1 the rate is too high: the network keeps no normalisation that would forgive it.

ge:summary Offline trainer of the blueprint reader: paints, trains, keeps checkpoints
ge:keywords train trainer reader pytorch metal cuda painter synthetic checkpoint blueprint
ge:skill textures
ge:test tests/blueprint_reader_test.cpp
"""
import argparse
import ctypes
import glob
import os
import subprocess
import sys
import threading
import time

import numpy as np
import torch
import torch.nn.functional as F

HERE = os.path.dirname(os.path.abspath(__file__))
ENGINE = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)
from critic import Critic, critic_loss, reader_loss, seen_by  # noqa: E402
from net import KINDS, Reader, soft2  # noqa: E402

SMALL, SIDE = 64, 512
FLOATS = np.ctypeslib.ndpointer(np.float32, flags="C")


def painter_library(out):
    lib = os.path.join(out, "libpaint.so")
    sources = [HERE + "/painter_c.cpp"]
    for d in ("blueprint", "blueprint/painter", "core/libm"):
        sources += [f for f in glob.glob(f"{ENGINE}/{d}/*.cpp") if os.path.basename(f) not in ("reader.cpp", "draw.cpp")]
    headers = glob.glob(ENGINE + "/blueprint/**/*.hpp", recursive=True)
    if not os.path.exists(lib) or os.path.getmtime(lib) < max(map(os.path.getmtime, [*sources, *headers, __file__])):
        cxx = os.environ.get("CXX", "c++")
        cpu = ["-march=native"] if cxx.endswith("g++") else []
        subprocess.run([cxx, "-std=c++20", "-O2", *cpu, "-ffp-contract=off", "-fPIC", "-shared", "-I" + ENGINE, *sources, "-o", lib, "-lpthread"], check=True)
    c = ctypes.CDLL(lib)
    c.ge_paint.argtypes = [ctypes.c_uint32] + [FLOATS] * 6 + [np.ctypeslib.ndpointer(np.uint8, flags="C")]
    return c


class Pool:
    """Painted textures, renewed all the time by the painter's threads; each is shown a few times."""

    def __init__(self, lib, size, workers, seed):
        self.lib, self.size, self.seed = lib, size, seed
        self.small = np.zeros((size, 3, SMALL, SMALL), np.float32)
        self.fine = np.zeros((size, 7, SIDE, SIDE), np.float16)
        self.kind = np.zeros((size, SMALL, SMALL), np.uint8)
        self.made, self.used, self.lock, self.reuse = 0, 0, threading.Lock(), 6
        for _ in range(workers):
            threading.Thread(target=self.work, daemon=True).start()

    def work(self):
        a = [np.empty(s, np.float32) for s in [(3, SMALL, SMALL), (3, SIDE, SIDE)] + [(SIDE, SIDE)] * 4]
        kind = np.empty((SMALL, SMALL), np.uint8)
        while True:
            with self.lock:
                n = self.seed + self.made
                slot = self.made % self.size
                wait = self.made > self.size and self.made * self.reuse > self.used + self.size * self.reuse
                if not wait:
                    self.made += 1
            if wait:
                time.sleep(0.02)
                continue
            self.lib.ge_paint(n & 0xFFFFFFFF, *a, kind)
            self.small[slot] = a[0]
            self.fine[slot, :3] = a[1]
            for i in range(4):
                self.fine[slot, 3 + i] = a[2 + i]
            self.kind[slot] = kind

    def batch(self, rng, n):
        while self.made < min(self.size, 64):
            time.sleep(0.1)
        ready = max(1, min(self.made - 8, self.size))
        at = rng.integers(0, ready, n)
        self.used += n
        small, fine, kind = self.small[at].copy(), self.fine[at].copy(), self.kind[at].copy()
        for i in range(n):  # a mirror, a shift, another hue: the lamp stays above
            if rng.random() < 0.5:
                small[i], fine[i], kind[i] = small[i, :, :, ::-1].copy(), fine[i, :, :, ::-1].copy(), kind[i, :, ::-1].copy()
            if rng.random() < 0.5:
                t, k = rng.random() * 2 * np.pi, rng.uniform(0.3, 1.2)
                c, s = k * np.cos(t), k * np.sin(t)
                for x in (small[i], fine[i]):
                    x[1], x[2] = c * x[1] - s * x[2], s * x[1] + c * x[2]
            if rng.random() < 0.5:
                k = rng.uniform(0.7, 1.25)
                small[i] *= k
                fine[i, :3] *= k
        hint = np.zeros((n, KINDS), np.float32)
        for i in range(n):  # the name says something half the time, and is wrong now and then
            if rng.random() < 0.5:
                most = np.bincount(kind[i].ravel(), minlength=KINDS)
                hint[i, most.argmax() if rng.random() < 0.9 else rng.integers(0, KINDS)] = 1
        return small, fine, kind, hint


def normal_of(z):
    gx, gy = (torch.roll(z, -1, 3) - torch.roll(z, 1, 3)) * 4, (torch.roll(z, -1, 2) - torch.roll(z, 1, 2)) * 4
    k = torch.rsqrt(1 + gx * gx + gy * gy)
    return torch.cat([gx * k, gy * k], 1)


def gain_of(t):
    return t.new_tensor([1.0, 2.0, 2.0])[None, :, None, None]


def loss_of(out, kinds, fine, kind, small):
    parts = {}
    e = (out[:, :3] - fine[:, :3]) * gain_of(out)
    # Weighed up: a colour off by a tenth of what a bump is off by shows as much.
    parts["colour"] = 32 * e.abs().mean()
    parts["edge"] = 32 * ((e - torch.roll(e, 1, 3)).abs().mean() + (e - torch.roll(e, 1, 2)).abs().mean())
    parts["light"] = 1.0 * (out[:, 3] - fine[:, 3]).abs().mean()
    z, zt = out[:, 4:5], fine[:, 4:5]
    # Slopes at every size, squashed so a cliff counts once. Half by distance squared: where the
    # picture leaves a bump in doubt, distance alone would have the reader draw none.
    slope = 0
    for k in (1, 2, 4, 8, 16):
        a, b = (z, zt) if k == 1 else (F.avg_pool2d(z, k), F.avg_pool2d(zt, k))
        gain = 8.0 / k
        for axis in (2, 3):
            ga, gb = (a - torch.roll(a, 1, axis)) * gain, (b - torch.roll(b, 1, axis)) * gain
            miss = ga / torch.sqrt(1 + ga * ga) - gb / torch.sqrt(1 + gb * gb)
            slope = slope + 0.3 * miss.abs().mean() + 1.0 * (miss * miss).mean()
    parts["slope"] = slope
    parts["normal"] = 1.0 * (normal_of(z) - normal_of(zt)).abs().mean()
    parts["rough"] = 0.5 * (out[:, 5] - fine[:, 5]).abs().mean()
    parts["metal"] = 0.3 * (out[:, 6] - fine[:, 6]).abs().mean()
    parts["kind"] = 0.03 * F.cross_entropy(kinds, kind.long())
    total = sum(parts.values())
    with torch.no_grad():  # shown, not learned from: how like the true slopes these are, 1 the same
        a, b = normal_of(F.avg_pool2d(z, 4) / 4), normal_of(F.avg_pool2d(zt, 4) / 4)
        plain = (soft2(soft2(soft2(small))) - fine[:, :3]) * gain_of(out)
        parts["plain"] = parts["colour"] / (32 * plain.abs().mean())  # below 1: better than plain enlarging
        parts["alike"] = (a * b).mean() / ((a * a).mean() * (b * b).mean()).sqrt().clamp_min(1e-9)
    return total, parts


def main():
    p = argparse.ArgumentParser()
    p.add_argument("--out", required=True)
    p.add_argument("--begin", help="a checkpoint whose weights a new --out starts from, its step and rate anew")
    p.add_argument("--minutes", type=float, default=600)
    p.add_argument("--batch", type=int, default=16)
    p.add_argument("--pool", type=int, default=1500, help="textures kept in memory, 3.7 MB each")
    p.add_argument("--workers", type=int, default=max(2, (os.cpu_count() or 4) - 2))
    p.add_argument("--rate", type=float, default=5e-4)
    p.add_argument("--steps", type=int, default=200000, help="the length of the learning rate's fall")
    p.add_argument("--wide", type=float, default=1.0, help="the network's width")
    p.add_argument("--critic", type=float, default=0, help="the critic's weight, 0.03 or so; 0 trains without it")
    p.add_argument("--device", default="mps" if torch.backends.mps.is_available() else "cuda" if torch.cuda.is_available() else "cpu")
    a = p.parse_args()
    a.out = os.path.expanduser(a.out)
    os.makedirs(a.out, exist_ok=True)
    keep = os.path.join(a.out, "last.pt")
    w = lambda *c: tuple(int(round(x * a.wide / 8)) * 8 for x in c)  # noqa: E731
    shape = dict(c=w(56, 64, 80, 96), up=w(48, 24), deep=3)
    step, state = 0, None
    if os.path.exists(keep):
        state = torch.load(keep, map_location="cpu", weights_only=True)
        shape, step = state["shape"], state["step"]
    elif a.begin:
        begun = torch.load(os.path.expanduser(a.begin), map_location="cpu", weights_only=True)
        shape = begun["shape"]
    net, mean = (Reader(**shape).to(a.device, memory_format=torch.channels_last) for _ in range(2))
    opt = torch.optim.AdamW(net.parameters(), a.rate, betas=(0.9, 0.99), weight_decay=1e-4)
    if state:
        net.load_state_dict(state["net"]), mean.load_state_dict(state["mean"]), opt.load_state_dict(state["opt"])
    elif a.begin:
        net.load_state_dict(begun["mean"]), mean.load_state_dict(begun["mean"])
    else:
        mean.load_state_dict(net.state_dict())
    critic = None
    if a.critic > 0:
        critic = Critic().to(a.device)
        judge = torch.optim.Adam(critic.parameters(), 2e-4, betas=(0.5, 0.99))
        if state:
            critic.load_state_dict(state["critic"]), judge.load_state_dict(state["judge"])
    print(f"{sum(x.numel() for x in net.parameters())} weights on {a.device}, from step {step}", flush=True)
    pool = Pool(painter_library(a.out), a.pool, a.workers, 1000003 * (step + 1))
    rng = np.random.default_rng(step)
    start = said = saved = time.time()
    sums, count = {}, 0

    def save():
        all_of = dict(shape=shape, step=step, net=net.state_dict(), mean=mean.state_dict(), opt=opt.state_dict())
        if critic:
            all_of.update(critic=critic.state_dict(), judge=judge.state_dict())
        torch.save(all_of, keep + ".new")
        os.replace(keep + ".new", keep)

    while time.time() - start < a.minutes * 60 and step < a.steps:
        for g in opt.param_groups:
            g["lr"] = float(a.rate * min(1, (step + 1) / 200) * (0.02 + 0.98 * 0.5 * (1 + np.cos(np.pi * step / a.steps))))
        small, fine, kind, hint = (torch.from_numpy(x).to(a.device) for x in pool.batch(rng, a.batch))
        out, kinds = net(small.contiguous(memory_format=torch.channels_last), hint)
        loss, parts = loss_of(out, kinds, fine.float(), kind, small)
        if critic:
            side = SIDE // 2
            corner = rng.integers(0, SIDE - side + 1, 2) // 8 * 8
            real, fake = (seen_by(m, small, normal_of, corner, side) for m in (fine.float(), out))
            told = critic_loss(critic, real, fake.detach())
            judge.zero_grad(set_to_none=True)
            told.backward()
            judge.step()
            fooled, unlike = reader_loss(critic, real, fake)
            loss = loss + a.critic * min(1, (step + 1) / 1000) * (fooled + 4 * unlike)
            parts.update(told=told, fooled=fooled, unlike=unlike)
        opt.zero_grad(set_to_none=True)
        loss.backward()
        torch.nn.utils.clip_grad_norm_(net.parameters(), 1.0)
        opt.step()
        with torch.no_grad():
            k = min(0.999, (step + 1) / (step + 10))
            for m, n in zip(mean.parameters(), net.parameters()):
                m.lerp_(n, 1 - k)
        step += 1
        count += 1
        if count % 10 == 0:
            for n, v in parts.items():
                sums.setdefault(n, []).append(v.detach())
        if time.time() - said > 60:
            line = "  ".join(f"{n} {torch.stack(v).mean().item():.4f}" for n, v in sums.items())
            print(f"step {step}  {(time.time() - said) / count * 1000:.0f} ms  painted {pool.made}  {line}", flush=True)
            said, sums, count = time.time(), {}, 0
        if time.time() - saved > 300:
            save()
            saved = time.time()
    save()
    print(f"done at step {step}: {keep}", flush=True)


if __name__ == "__main__":
    main()
