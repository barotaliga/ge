#!/usr/bin/env python3
"""The offline trainer of the bots' net (docs/goals/M82.md): rows files in, a weights file out.

It reads the training rows a lab wrote off people's client recordings (`make lab LAB=se-botml
ARGS="--demos=<folder> --basedir=<games> --game=<folder> --rows=<file.gerows>"`: a row is what a
player could see of his place in a map and what his hands did), trains a small dense net to pick
what the person picked, and writes it as a `.genet` file the game runs in C++
(kits/shooterbots/net.hpp). It never runs in a game and CI never runs it.

    python3 kits/shooterbots/train/botml_train.py rows.gerows [more.gerows ...] --out bot.genet
        [--epochs 8] [--width 256] [--depth 3] [--batch 4096] [--lr 0.001] [--device auto]
    python3 kits/shooterbots/train/botml_train.py @rows.txt --out bot.genet   # a list, a path a line

`secli bots train` (games/shooters_edge/cli/bots_train.hpp) keeps a store of rows and runs this over
the new recordings and a share of the old ones.

Needs numpy and PyTorch. `--device auto` takes a GPU when there is one (Apple's `mps`, then
`cuda`), else the CPU. One row in ten (whole blocks of 8192 rows in file order, so a held-out row's
neighbours in time are held out with it) is never trained on, and each epoch prints every head's
share of an even sample of those rows (`--held-most`) where the net's pick is the person's, and a
line a quarter epoch.

THE ROWS ARE STREAMED: only the files' block headers are read at the start; each epoch shuffles the
blocks and reads them a pool at a time (`--pool` rows, unpacked on four threads while the pool before
trains), shuffled within the pool. Memory stays near two pools and the sample (about 3 GB) however
many recordings there are, so a store of 20,000 trains in one run. MEASURED (12-06, 100 recordings,
4.9 M rows, 8 epochs, MPS): 88 s against 151 s with every row in memory, the same agreement on
recordings no net saw (move 58.3% against 58.4%).

THE MATCH INPUTS (view 6's 108..117: the mode, the lead, the time left, his own rank; net_view.hpp) are kept in
the rows but left out of training unless `--match` asks for them: on the first 93 recordings a net
that saw them did worse on recordings it never trained on (they pick out a recording more than they
teach a way to move), so they wait for many more recordings and the heads that decide what to do
(docs/goals/M82.md). View 8's team words (132..156: what mates last said) are left out the same
way: measured, they move the hands no better, and view 9's places they named (157..196) with them. Left out, they are zeroed in the rows and their weights are zero in the file,
so a bot's game may fill them and the net is not moved by it.

THE FILES are the C++ side's, stated there: the rows file in
games/shooters_edge/client/demos/demo_rows.hpp, the net file in kits/shooterbots/net.hpp. Both name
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
from concurrent.futures import ThreadPoolExecutor

import numpy as np

ROWS_MAGIC = b"GEROWS2\0"
ROWS_MAGIC_PLAIN = b"GEROWS1\0"  # the older plain form, still read
NET_MAGIC = b"GENET1\0\0"
BLOCK = 8192
# The match inputs by the view's version: (first, last + 1).
MATCH_INPUTS = {6: [(108, 118)], 7: [(108, 118)], 8: [(108, 118), (132, 157)],
                9: [(108, 118), (132, 197)]}
# A pick a recording does not tell (the weapon fired with, from a server recording): no loss, no score.
UNKNOWN = 255


def index_rows(path):
    """A rows file's header and its blocks, read off the block headers alone (nothing unpacked):
    (view version, inputs, head sizes, plain, [(where the block's bytes start, rows, bytes)]).
    GEROWS1 (plain floats, no blocks) is cut into spans of 65,536 rows."""
    with open(path, "rb") as f:
        head = f.read(20)
        if len(head) < 20 or head[:8] not in (ROWS_MAGIC, ROWS_MAGIC_PLAIN):
            sys.exit(f"{path}: not a rows file (no GEROWS2). Next: write it with secli bots train")
        version, inputs, heads = struct.unpack("<III", head[8:20])
        sizes = tuple(struct.unpack(f"<{heads}I", f.read(4 * heads)))
        at = 20 + 4 * heads
        end = f.seek(0, 2)
        spans = []
        if head[:8] == ROWS_MAGIC_PLAIN:
            row = 4 * inputs + heads
            total = (end - at) // row
            for first in range(0, total, 65536):
                count = min(65536, total - first)
                spans.append((at + first * row, count, count * row))
            return version, inputs, sizes, True, spans
        while at + 8 <= end:
            f.seek(at)
            count, size = struct.unpack("<II", f.read(8))
            spans.append((at + 8, count, size))
            at += 8 + size
    return version, inputs, sizes, False, spans


def read_block(path, at, count, size, plain, inputs, heads):
    """One block of a rows file: (views float16 [count, inputs], picks uint8 [count, heads]). The
    views stay halves (what GEROWS2 holds; GEROWS1's floats are made halves): half the memory of
    floats, made floats a batch at a time on the device."""
    with open(path, "rb") as f:
        f.seek(at)
        data = f.read(size)
    if plain:
        row = np.dtype([("view", "<f4", (inputs,)), ("pick", "u1", (heads,))])
        rows = np.frombuffer(data, dtype=row, count=count)
        return rows["view"].astype(np.float16), np.ascontiguousarray(rows["pick"])
    raw = zlib.decompress(data, -15)
    if len(raw) != count * (2 * inputs + heads):
        sys.exit(f"{path}: a block does not unpack whole. Next: write the file again")
    planes = np.frombuffer(raw, dtype=np.uint8, count=2 * inputs * count).reshape(inputs, 2, count)
    halves = (planes[:, 0, :].astype(np.uint16) | (planes[:, 1, :].astype(np.uint16) << 8)).view("<f2")
    picks = np.frombuffer(raw, dtype=np.uint8, offset=2 * inputs * count).reshape(heads, count).T
    return np.ascontiguousarray(halves.T), np.ascontiguousarray(picks)


def read_rows(path):
    """The rows file at `path` whole: (view version, head sizes, views float16 [n, inputs], picks
    uint8 [n, heads]). The trainer streams blocks instead; this is for a tool that looks at one file."""
    version, inputs, sizes, plain, spans = index_rows(path)
    parts = [read_block(path, at, count, size, plain, inputs, len(sizes)) for at, count, size in spans]
    if not parts:
        return version, sizes, np.empty((0, inputs), np.float16), np.empty((0, len(sizes)), np.uint8)
    return version, sizes, np.concatenate([v for v, _ in parts]), np.concatenate([p for _, p in parts])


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
    p.add_argument("--pool", type=int, default=2_000_000, help="rows read and shuffled together (about 270 bytes a row, two pools at once)")
    p.add_argument("--held-most", type=int, default=2_000_000, help="held-out rows scored after each epoch (an even sample, kept in memory)")
    p.add_argument("--init", default="", help="a .genet file to go on from (its width and depth; the same view)")
    args = p.parse_args()

    import torch

    torch.manual_seed(args.seed)
    device = args.device
    if device == "auto":
        device = "mps" if torch.backends.mps.is_available() else "cuda" if torch.cuda.is_available() else "cpu"

    # Every file's blocks, from their headers alone: the rows themselves are read a pool at a time.
    version, sizes, inputs, blocks, n = None, None, None, [], 0
    for path in args.rows:
        v, i, s, plain, spans = index_rows(path)
        if version is not None and (v, i, s) != (version, inputs, sizes):
            sys.exit(f"{path}: another view version or other heads than {args.rows[0]}. Next: write every rows file with the same build")
        version, inputs, sizes = v, i, s
        for at, count, size in spans:
            if args.most and n >= args.most:
                break
            use = min(count, args.most - n) if args.most else count
            # The held-out rows: whole runs of BLOCK rows in file order, one run in ten, so a held-out
            # row's neighbours in time are held out with it.
            held = ((n + np.arange(use)) // BLOCK) % 10 == 9
            blocks.append((path, at, count, size, plain, use, held))
            n += use
    quiet = None if args.match else MATCH_INPUTS.get(version)
    if quiet is not None:
        told = ", ".join(f"{a}..{b - 1}" for a, b in quiet)
        print(f"the match and team-word inputs {told} left out (--match to train on them)", flush=True)
    if n < 2 * BLOCK:
        sys.exit(f"{n} rows are too few to hold some out. Next: read more recordings into the rows file")
    held_total = sum(int(b[6].sum()) for b in blocks)
    train_total = n - held_total
    stride = max(1, -(-held_total // args.held_most))  # the scored sample: every stride-th held row
    print(f"{n} rows in {len(blocks)} blocks of {len(args.rows)} files, {inputs} inputs, heads {sizes}, "
          f"{held_total} held out ({-(-held_total // stride)} scored), device {device}, "
          f"{args.pool} rows read at a time", flush=True)

    def read(k):
        path, at, count, size, plain, use, held = blocks[k]
        views, picks = read_block(path, at, count, size, plain, inputs, len(sizes))
        views, picks = views[:use], picks[:use]
        if quiet is not None:
            for a, b in quiet:
                views[:, a:b] = 0
        return views, picks, held

    def pools(rng):
        """The blocks in a shuffled order, gathered into pools of about `--pool` rows."""
        group, rows = [], 0
        for k in rng.permutation(len(blocks)):
            group.append(int(k))
            rows += blocks[k][5]
            if rows >= args.pool:
                yield group
                group, rows = [], 0
        if group:
            yield group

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
    per_epoch = (train_total + args.batch - 1) // args.batch
    sched = torch.optim.lr_scheduler.OneCycleLR(opt, max_lr=args.lr, total_steps=args.epochs * per_epoch)
    starts = np.concatenate([[0], np.cumsum(sizes)])

    def loss_of(scores, y):
        total = 0.0
        for h in range(len(sizes)):
            known = y[:, h] != UNKNOWN
            if known.any():
                total = total + torch.nn.functional.cross_entropy(scores[known, starts[h] : starts[h + 1]], y[known, h])
        return total

    held_x, held_y = [], []  # the scored sample, gathered in the first epoch

    def agreement():
        net.eval()
        right = torch.zeros(len(sizes), device=device)
        told = torch.zeros(len(sizes), device=device)
        with torch.no_grad():
            for views, picks in zip(held_x, held_y):
                for i in range(0, len(views), 65536):
                    x = torch.from_numpy(views[i : i + 65536]).to(device).float()
                    y = torch.from_numpy(picks[i : i + 65536].astype(np.int64)).to(device)
                    scores = net(x)
                    for h in range(len(sizes)):
                        pick = scores[:, starts[h] : starts[h + 1]].argmax(dim=1)
                        right[h] += (pick == y[:, h]).sum()
                        told[h] += (y[:, h] != UNKNOWN).sum()
        net.train()
        return (right / told.clamp(min=1)).tolist()

    names = ["move", "jump", "fire", "yaw", "pitch"]
    began = time.time()
    tell = max(1, per_epoch // 4)  # a line a quarter epoch
    reader = ThreadPoolExecutor(max_workers=4)
    for epoch in range(args.epochs):
        rng = np.random.default_rng(args.seed + epoch)
        groups = list(pools(rng))
        total, batches = 0.0, 0
        short = None  # rows short of a batch at a pool's end, carried into the next pool

        def step(x_rows, y_rows):
            nonlocal total, batches
            x = torch.from_numpy(x_rows).to(device).float()
            y = torch.from_numpy(y_rows.astype(np.int64)).to(device)
            opt.zero_grad(set_to_none=True)
            loss = loss_of(net(x), y)
            loss.backward()
            opt.step()
            sched.step()
            total += loss.item()
            batches += 1
            if batches % tell == 0:
                print(f"  epoch {epoch + 1}: {100 * batches // per_epoch}%  loss {total / batches:.4f}  ({time.time() - began:.0f} s)", flush=True)

        coming = [reader.submit(read, k) for k in groups[0]]
        for g in range(len(groups)):
            parts = [f.result() for f in coming]
            # The next pool is read and unpacked while this one trains.
            coming = [reader.submit(read, k) for k in groups[g + 1]] if g + 1 < len(groups) else []
            views = np.concatenate([v for v, _, _ in parts])
            picks = np.concatenate([p for _, p, _ in parts])
            held = np.concatenate([h for _, _, h in parts])
            del parts
            if epoch == 0:
                sample = np.flatnonzero(held)[::stride]
                held_x.append(views[sample])
                held_y.append(picks[sample])
            rows = np.flatnonzero(~held)
            rng.shuffle(rows)
            last = g + 1 == len(groups)
            at = 0
            if short is not None:
                take = np.sort(rows[: args.batch - len(short[0])])
                x, y = np.concatenate([short[0], views[take]]), np.concatenate([short[1], picks[take]])
                at, short = len(take), None
                if len(x) == args.batch or last:
                    step(x, y)
                else:
                    short = (x, y)
            for i in range(at, len(rows), args.batch):
                take = np.sort(rows[i : i + args.batch])
                if len(take) < args.batch and not last:
                    short = (views[take], picks[take])
                    break
                step(views[take], picks[take])
        if short is not None:
            step(*short)
        shares = agreement()
        told = "  ".join(f"{names[h] if h < len(names) else h} {100 * s:.1f}%" for h, s in enumerate(shares))
        print(f"epoch {epoch + 1}/{args.epochs}  loss {total / batches:.4f}  held out: {told}  ({time.time() - began:.0f} s)", flush=True)
    reader.shutdown()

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
