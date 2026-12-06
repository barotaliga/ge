#!/usr/bin/env python3
"""The offline trainer of the bots' net (docs/goals/M82.md): rows files in, a weights file out.

It reads the training rows a lab wrote off people's client recordings (`make lab LAB=se-botml
ARGS="--demos=<folder> --basedir=<games> --game=<folder> --rows=<file.gerows>"`: a row is what a
player could see of his place in a map and what his hands did), trains a small dense net to pick
what the person picked, and writes it as a `.genet` file the game runs in C++
(genres/shooterbots/net.hpp). It never runs in a game and CI never runs it.

    python3 genres/shooterbots/train/botml_train.py rows.gerows [more.gerows ...] --out bot.genet
        [--epochs 8] [--width 256] [--depth 3] [--batch 4096] [--lr 0.001] [--device auto]
    python3 genres/shooterbots/train/botml_train.py @rows.txt --out bot.genet   # a list, a path a line

`secli bots train` (games/shooters_edge/cli/bots_train.hpp) keeps a store of rows and runs this over
the new recordings and a share of the old ones.

Needs numpy and PyTorch. `--device auto` takes a GPU when there is one (Apple's `mps`, then
`cuda`), else the CPU. One row in ten (whole blocks of 8192 rows in file order, so a held-out row's
neighbours in time are held out with it) is never trained on, and each epoch prints every head's
share of those rows where the net's pick is the person's. It prints each rows file as it is read
and a line a quarter epoch. The rows are held as half floats (what the files hold), made floats a
batch at a time on the device, so 36 GB holds about 1000 recordings' rows.

THE MATCH INPUTS (view 6's 108..117: the mode, the lead, the time left, his own rank; net_view.hpp) are kept in
the rows but left out of training unless `--match` asks for them: on the first 93 recordings a net
that saw them did worse on recordings it never trained on (they pick out a recording more than they
teach a way to move), so they wait for many more recordings and the heads that decide what to do
(docs/goals/M82.md). View 8's team words (132..156: what mates last said) are left out the same
way: measured, they move the hands no better. Left out, they are zeroed in the rows and their weights are zero in the file,
so a bot's game may fill them and the net is not moved by it.

THE FILES are the C++ side's, stated there: the rows file in
games/shooters_edge/client/demo_rows.hpp, the net file in genres/shooterbots/net.hpp. Both name
the view's version; the trainer copies it through, so a net is refused by a build whose view moved.

ge:summary The bots' net trained offline from rows files with PyTorch, written as a .genet file
ge:keywords bot-ml, trainer, botml_train, pytorch, behaviour-cloning, imitation, gerows, genet
ge:skill shooterbots
"""

import argparse
import struct
import sys
import time
import zlib

import numpy as np

ROWS_MAGIC = b"GEROWS2\0"
ROWS_MAGIC_PLAIN = b"GEROWS1\0"  # the older plain form, still read
NET_MAGIC = b"GENET1\0\0"
BLOCK = 8192
# The match inputs by the view's version: (first, last + 1).
MATCH_INPUTS = {6: [(108, 118)], 7: [(108, 118)], 8: [(108, 118), (132, 157)]}
# A pick a recording does not tell (the weapon fired with, from a server recording): no loss, no score.
UNKNOWN = 255


def read_header(data, path):
    """A rows file's header: (view version, head sizes, where the rows start)."""
    if len(data) < 20 or data[:8] not in (ROWS_MAGIC, ROWS_MAGIC_PLAIN):
        sys.exit(f"{path}: not a rows file (no GEROWS2). Next: write it with secli bots train")
    version, inputs, heads = struct.unpack("<III", data[8:20])
    sizes = struct.unpack(f"<{heads}I", data[20 : 20 + 4 * heads])
    return version, inputs, tuple(sizes), 20 + 4 * heads


def count_rows(path):
    """The rows a rows file holds, read off its block headers alone (nothing unpacked)."""
    with open(path, "rb") as f:
        data = f.read()
    version, inputs, sizes, at = read_header(data, path)
    if data[:8] == ROWS_MAGIC_PLAIN:
        return (len(data) - at) // (4 * inputs + len(sizes))
    n = 0
    while at < len(data):
        count, size = struct.unpack_from("<II", data, at)
        n += count
        at += 8 + size
    return n


def read_rows(path):
    """The rows file at `path`: (view version, head sizes, views float16 [n, inputs], picks uint8
    [n, heads]). GEROWS2 (blocks packed column by column, the views as halves) keeps its halves;
    the older GEROWS1 (plain floats) is turned to halves. Halves are what the rows hold, and half
    the memory of floats, so a run holds twice the recordings; a batch is made floats on the
    device."""
    with open(path, "rb") as f:
        data = f.read()
    version, inputs, sizes, at = read_header(data, path)
    heads = len(sizes)
    if data[:8] == ROWS_MAGIC_PLAIN:
        row = np.dtype([("view", "<f4", (inputs,)), ("pick", "u1", (heads,))])
        plain = np.frombuffer(data, dtype=row, offset=at)
        return version, sizes, plain["view"].astype(np.float16), np.ascontiguousarray(plain["pick"])
    views, picks = [], []
    while at < len(data):
        count, size = struct.unpack_from("<II", data, at)
        at += 8
        plain = zlib.decompress(data[at : at + size], -15)
        at += size
        if len(plain) != count * (2 * inputs + heads):
            sys.exit(f"{path}: a block does not unpack whole. Next: write the file again")
        planes = np.frombuffer(plain, dtype=np.uint8, count=2 * inputs * count).reshape(inputs, 2, count)
        halves = (planes[:, 0, :].astype(np.uint16) | (planes[:, 1, :].astype(np.uint16) << 8)).view("<f2")
        views.append(halves.T)
        picks.append(np.frombuffer(plain, dtype=np.uint8, offset=2 * inputs * count).reshape(heads, count).T)
    if not views:
        return version, sizes, np.empty((0, inputs), np.float16), np.empty((0, heads), np.uint8)
    return version, sizes, np.concatenate(views), np.concatenate(picks)


def write_net(path, version, inputs, layers):
    """`layers`: a list of (weights [out, in] float32, biases [out] float32, relu)."""
    with open(path, "wb") as f:
        f.write(NET_MAGIC)
        f.write(struct.pack("<III", version, inputs, len(layers)))
        for weights, biases, relu in layers:
            f.write(struct.pack("<II", weights.shape[0], 1 if relu else 0))
            f.write(np.ascontiguousarray(weights, dtype="<f4").tobytes())
            f.write(np.ascontiguousarray(biases, dtype="<f4").tobytes())


def read_net(path):
    """The net file at `path`: (view version, inputs, [(weights [out, in], biases [out], relu)])."""
    data = open(path, "rb").read()
    if data[:8] != NET_MAGIC:
        sys.exit(f"{path}: not a net file (no GENET1). Next: name a .genet file the trainer wrote")
    version, inputs, count = struct.unpack_from("<III", data, 8)
    at, size, layers = 20, inputs, []
    for _ in range(count):
        out, relu = struct.unpack_from("<II", data, at)
        at += 8
        weights = np.frombuffer(data, "<f4", out * size, at).reshape(out, size)
        at += 4 * out * size
        biases = np.frombuffer(data, "<f4", out, at)
        at += 4 * out
        layers.append((weights, biases, bool(relu)))
        size = out
    return version, inputs, layers


def main():
    p = argparse.ArgumentParser(description="Train the bots' net from rows files.", fromfile_prefix_chars="@")
    p.add_argument("rows", nargs="+", help="rows files (.gerows) of one view version; @<list> reads their paths a line each")
    p.add_argument("--out", required=True, help="the weights file to write (.genet)")
    p.add_argument("--epochs", type=int, default=8)
    p.add_argument("--width", type=int, default=256)
    p.add_argument("--depth", type=int, default=3, help="hidden layers")
    p.add_argument("--batch", type=int, default=4096)
    p.add_argument("--lr", type=float, default=1e-3)
    p.add_argument("--device", default="auto", help="auto, cpu, mps or cuda")
    p.add_argument("--seed", type=int, default=1)
    p.add_argument("--most", type=int, default=0, help="train on at most this many rows (0: all)")
    p.add_argument("--match", action="store_true", help="train on the match and team-word inputs too (mode, lead, time left; what mates said)")
    p.add_argument("--init", default="", help="a .genet file to go on from (its width and depth; the same view)")
    args = p.parse_args()

    import torch

    torch.manual_seed(args.seed)
    device = args.device
    if device == "auto":
        device = "mps" if torch.backends.mps.is_available() else "cuda" if torch.cuda.is_available() else "cpu"

    # Every file's rows into one array made once (its size from the block headers), so the peak is
    # the rows and one file, never two copies of all of them.
    counts = [count_rows(path) for path in args.rows]
    total = sum(counts)
    if args.most:
        total = min(total, args.most)
    version, sizes, views, picks, n = None, None, None, None, 0
    for i, path in enumerate(args.rows):
        if n >= total:
            break
        v, s, view, pick = read_rows(path)
        if version is not None and (v, s) != (version, sizes):
            sys.exit(f"{path}: another view version or other heads than {args.rows[0]}. Next: write every rows file with the same build")
        if views is None:
            version, sizes = v, s
            views = np.empty((total, view.shape[1]), np.float16)
            picks = np.empty((total, len(s)), np.uint8)
        k = min(len(view), total - n)
        views[n : n + k], picks[n : n + k] = view[:k], pick[:k]
        n += k
        print(f"  read {i + 1}/{len(args.rows)} {path}: {k} rows", flush=True)
    inputs = views.shape[1]
    quiet = None if args.match else MATCH_INPUTS.get(version)
    if quiet is not None:
        for a, b in quiet:
            views[:, a:b] = 0
        told = ", ".join(f"{a}..{b - 1}" for a, b in quiet)
        print(f"the match and team-word inputs {told} left out (--match to train on them)", flush=True)
    if n < 2 * BLOCK:
        sys.exit(f"{n} rows are too few to hold some out. Next: read more recordings into the rows file")
    held = (np.arange(n) // BLOCK) % 10 == 9
    train_rows, held_rows = np.flatnonzero(~held), np.flatnonzero(held)
    del held
    print(f"{n} rows, {inputs} inputs, heads {sizes}, {len(held_rows)} held out, device {device}, "
          f"{views.nbytes / 2**30:.1f} GB of rows", flush=True)

    def batch(rows):
        """The rows at `rows` (sorted, so the gather reads memory in order) as floats on the device."""
        rows = np.sort(rows)
        x = torch.from_numpy(views[rows]).to(device).float()
        y = torch.from_numpy(picks[rows].astype(np.int64)).to(device)
        return x, y

    start = read_net(args.init) if args.init else None
    if start is not None:
        if start[0] != version or start[1] != inputs or start[2][-1][0].shape[0] != sum(sizes):
            sys.exit(f"{args.init} was trained on another view or other heads. Next: train from nothing (no --init)")
        args.width, args.depth = start[2][0][0].shape[0], len(start[2]) - 1
        print(f"going on from {args.init}", flush=True)
    dims = [inputs] + [args.width] * args.depth + [sum(sizes)]
    mods = []
    for i in range(len(dims) - 1):
        mods.append(torch.nn.Linear(dims[i], dims[i + 1]))
        if i < len(dims) - 2:
            mods.append(torch.nn.ReLU())
    if start is not None:
        with torch.no_grad():
            for m, (weights, biases, _) in zip([m for m in mods if isinstance(m, torch.nn.Linear)], start[2]):
                m.weight.copy_(torch.from_numpy(weights.copy()))
                m.bias.copy_(torch.from_numpy(biases.copy()))
    net = torch.nn.Sequential(*mods).to(device)
    opt = torch.optim.AdamW(net.parameters(), lr=args.lr, weight_decay=1e-4)
    steps = args.epochs * ((len(train_rows) + args.batch - 1) // args.batch)
    sched = torch.optim.lr_scheduler.OneCycleLR(opt, max_lr=args.lr, total_steps=steps)
    starts = np.concatenate([[0], np.cumsum(sizes)])

    def loss_of(scores, y):
        total = 0.0
        for h in range(len(sizes)):
            known = y[:, h] != UNKNOWN
            if known.any():
                total = total + torch.nn.functional.cross_entropy(scores[known, starts[h] : starts[h + 1]], y[known, h])
        return total

    def agreement():
        net.eval()
        right = torch.zeros(len(sizes), device=device)
        told = torch.zeros(len(sizes), device=device)
        with torch.no_grad():
            for i in range(0, len(held_rows), 65536):
                x, y = batch(held_rows[i : i + 65536])
                scores = net(x)
                for h in range(len(sizes)):
                    pick = scores[:, starts[h] : starts[h + 1]].argmax(dim=1)
                    right[h] += (pick == y[:, h]).sum()
                    told[h] += (y[:, h] != UNKNOWN).sum()
        net.train()
        return (right / told.clamp(min=1)).tolist()

    names = ["move", "jump", "fire", "yaw", "pitch"]
    began = time.time()
    tell = max(1, len(train_rows) // args.batch // 4)  # a line a quarter epoch
    for epoch in range(args.epochs):
        order = np.random.default_rng(args.seed + epoch).permutation(train_rows)
        total, batches = 0.0, 0
        for i in range(0, len(order), args.batch):
            x, y = batch(order[i : i + args.batch])
            opt.zero_grad(set_to_none=True)
            loss = loss_of(net(x), y)
            loss.backward()
            opt.step()
            sched.step()
            total += loss.item()
            batches += 1
            if batches % tell == 0:
                print(f"  epoch {epoch + 1}: {100 * i // len(order)}%  loss {total / batches:.4f}  ({time.time() - began:.0f} s)", flush=True)
        shares = agreement()
        told = "  ".join(f"{names[h] if h < len(names) else h} {100 * s:.1f}%" for h, s in enumerate(shares))
        print(f"epoch {epoch + 1}/{args.epochs}  loss {total / batches:.4f}  held out: {told}  ({time.time() - began:.0f} s)", flush=True)

    layers = []
    linear = [m for m in net if isinstance(m, torch.nn.Linear)]
    if quiet is not None:
        with torch.no_grad():
            for a, b in quiet:
                linear[0].weight[:, a:b] = 0
    for i, m in enumerate(linear):
        layers.append((m.weight.detach().cpu().numpy(), m.bias.detach().cpu().numpy(), i < len(linear) - 1))
    write_net(args.out, version, inputs, layers)
    print(f"wrote {args.out}: {sum(w.size + b.size for w, b, _ in layers)} weights", flush=True)


if __name__ == "__main__":
    main()
