#!/usr/bin/env python3
"""The offline trainer of the bots' where head (kits/shooterbots/where.hpp): rows in, a .genet out.

The rows come from the se-roles lab over people's multiview team recordings, one file each:

    make lab LAB=se-roles ARGS="--demo=<match.mvd> --basedir=<games> --rows=<rows/match.tsv>"

A row is one player every 0.5 s: per key-area kind (ra ya rl lg quad pent ring mh) the distance to
its nearest over 2048, the teammates holding one over 4 and whether he stands within one; the kind
he holds now, his team's plan and its first area's kind; and the label, the kind he holds 10 s on
(8: roaming). Later columns (item clocks, teammates' words) are read past and not trained on: they
helped too little (where.hpp). The view this writes is `where_view`'s, version 1001.

    python3 -I kits/shooterbots/train/where_train.py <rows folder> --out where.genet
        [--epochs 8] [--width 64] [--held 5]

One recording in `--held` is never trained on; the trainer prints the share of its rows the net
gets right, and the share when the player moved on, beside "he stays". It never runs in a game and
CI never runs it. Needs numpy and PyTorch.

ge:summary The where head trained offline from se-roles rows with PyTorch, written as a .genet file
ge:keywords where-head, trainer, where_train, pytorch, genet, key-areas
ge:skill shooterbots
"""

import argparse
import glob
import struct
import sys

import numpy as np

VIEW_VERSION = 1001  # where.hpp kWhereViewVersion
KINDS = 8
NET_MAGIC = b"GENET1\0\0"


def read_rows(folder):
    """Every row of every .tsv in `folder`: (inputs [n, 45], labels [n], held [n], recording [n])."""
    parts, labels, held, rec = [], [], [], []
    for i, path in enumerate(sorted(glob.glob(folder + "/*.tsv"))):
        rows = [line.rstrip("\n").split("\t") for line in open(path)]
        rows = [r for r in rows if len(r) >= 31]
        if not rows:
            continue
        a = np.array([[float(v) for v in r[3:31]] for r in rows], np.float32)
        parts.append(a)
        rec += [i] * len(rows)
    if not parts:
        sys.exit(f"{folder}: no rows. Next: write them with the se-roles lab's --rows")
    a = np.concatenate(parts)
    held, plan, plan_kind, labels = (a[:, 24 + k].astype(int) for k in range(4))
    return view(a[:, :24], held, plan, plan_kind), labels, held, np.array(rec)


def onehot(v, n):
    o = np.zeros((len(v), n), np.float32)
    o[np.arange(len(v)), np.clip(v, 0, n - 1)] = 1
    return o


def view(per_kind, held, plan, plan_kind):
    """where_view's layout: per kind (distance, mates, within), then held, plan, plan's kind."""
    return np.concatenate([per_kind, onehot(held, KINDS + 1), onehot(plan, 3),
                           onehot(plan_kind, KINDS + 1)], 1)


def write_net(path, inputs, layers):
    with open(path, "wb") as f:
        f.write(NET_MAGIC)
        f.write(struct.pack("<III", VIEW_VERSION, inputs, len(layers)))
        for weights, biases, relu in layers:
            f.write(struct.pack("<II", weights.shape[0], 1 if relu else 0))
            f.write(np.ascontiguousarray(weights, dtype="<f4").tobytes())
            f.write(np.ascontiguousarray(biases, dtype="<f4").tobytes())


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("rows")
    ap.add_argument("--out", required=True)
    ap.add_argument("--epochs", type=int, default=8)
    ap.add_argument("--width", type=int, default=64)
    ap.add_argument("--held", type=int, default=5)
    a = ap.parse_args()
    import torch
    import torch.nn as nn

    x, y, held, rec = read_rows(a.rows)
    test = rec % a.held == 0 if a.held > 0 else np.zeros(len(y), bool)
    torch.manual_seed(0)
    m = nn.Sequential(nn.Linear(x.shape[1], a.width), nn.ReLU(), nn.Linear(a.width, a.width),
                      nn.ReLU(), nn.Linear(a.width, KINDS + 1))
    opt = torch.optim.Adam(m.parameters(), 1e-3)
    xt, yt = torch.tensor(x[~test]), torch.tensor(y[~test])
    for epoch in range(a.epochs):
        perm = torch.randperm(len(xt))
        for i in range(0, len(xt), 512):
            b = perm[i:i + 512]
            loss = nn.functional.cross_entropy(m(xt[b]), yt[b])
            opt.zero_grad()
            loss.backward()
            opt.step()
        if test.any():
            with torch.no_grad():
                pred = m(torch.tensor(x[test])).argmax(1).numpy()
            yy, hh = y[test], held[test]
            moved = yy != hh
            print(f"epoch {epoch + 1}: right {np.mean(pred == yy):.3f} (stays {np.mean(hh == yy):.3f}),"
                  f" moved on {np.mean(pred[moved] == yy[moved]):.3f}", flush=True)
    lin = [l for l in m if isinstance(l, nn.Linear)]
    write_net(a.out, x.shape[1], [(l.weight.detach().numpy(), l.bias.detach().numpy(),
                                   i < len(lin) - 1) for i, l in enumerate(lin)])
    print(f"wrote {a.out}: {len(y)} rows, {len(set(rec.tolist()))} recordings")


if __name__ == "__main__":
    main()
