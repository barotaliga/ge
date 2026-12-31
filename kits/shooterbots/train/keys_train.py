#!/usr/bin/env python3
"""The offline trainer of the KEYS MODEL (docs/goals/M82.md § M82f): keys rows in, a weights file out.

A keys row is one stretch of a player's multiview track (his frame to his next) with the keys his own
client recording says he held in it (games/shooters_edge/client/demos/mvd_keys.hpp: the view, the heads).
`secli bots keys train <folder>` writes a rows file a game recorded both ways and runs this over them;
the net it writes guesses every player's keys off any multiview recording (`secli bots train --keys`).
It never runs in a game and CI never runs it.

    python3 kits/shooterbots/train/keys_train.py <rows folder | files> --out keys.genet
        [--held 0.2] [--epochs 25] [--width 256] [--depth 3] [--device auto] [--all] [--report r.json]

WHOLE GAMES ARE HELD OUT: a file is a game, and the games whose name hashes into the held share are
never trained on. On them it prints, for the simulation's search alone (the rows' fourth head, its
pick) and for the model: the move keys exact, jump exact, the share of true jumps found, fire held
exact (the search's column is the weapon's hint, the fifth head) and the share of true fire found;
then the same on the stretches whose truth is sure (the sixth head: both frames on the client
recording's own snapshots), and the model's stretches kept at each sureness (the move pick's odds
times the jump pick's) with their move keys exact. `--all` then trains again on every game for the net written (the numbers stay
the held-out run's). `--report` writes the numbers as JSON.

Needs numpy and PyTorch; reads the rows files with botml_train.py's reader (the same file format).

ge:summary The keys model trained offline from paired keys rows, whole games held out, .genet out
ge:keywords keys-model, keys_train, pytorch, mvd, multiview, key-recovery, reverse-training, held-out
ge:skill shooterbots
"""

import argparse
import hashlib
import json
import os
import sys
import time

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from botml_train import index_rows, read_block, write_net  # noqa: E402

KEYS_VIEW = 1001
LEARNT = (9, 2, 2)  # the heads the model answers: move, jump, fire
SURE = (0.0, 0.5, 0.7, 0.85, 0.95)


def held_game(path, share):
    """Whether a game (a file) is held out: its name's hash in the held share, the same every run."""
    name = os.path.splitext(os.path.basename(path))[0]
    h = int.from_bytes(hashlib.sha1(name.encode()).digest()[:4], "little")
    return (h % 1000) < share * 1000


def load(paths):
    games = []
    for path in paths:
        version, inputs, sizes, plain, spans = index_rows(path)
        if version != KEYS_VIEW:
            sys.exit(f"{path}: rows of view {version}, not the keys view {KEYS_VIEW}. Next: write it with secli bots keys train")
        parts = [read_block(path, at, count, size, plain, inputs, len(sizes)) for at, count, size in spans]
        if not parts:
            continue
        views = np.concatenate([v for v, _ in parts]).astype(np.float32)
        picks = np.concatenate([p for _, p in parts])
        games.append((path, views, picks))
    return games


def train(views, picks, args, device, torch):
    nn = torch.nn
    layers, width = [], views.shape[1]
    for _ in range(args.depth):
        layers += [nn.Linear(width, args.width), nn.ReLU()]
        width = args.width
    layers.append(nn.Linear(width, sum(LEARNT)))
    net = nn.Sequential(*layers).to(device)
    opt = torch.optim.Adam(net.parameters(), lr=args.lr)
    x_all = torch.from_numpy(views)
    y_all = torch.from_numpy(picks[:, : len(LEARNT)].astype(np.int64))
    n = len(views)
    rng = np.random.default_rng(args.seed)
    for epoch in range(args.epochs):
        order = rng.permutation(n)
        began, total = time.time(), 0.0
        for first in range(0, n, args.batch):
            idx = torch.from_numpy(order[first : first + args.batch])
            x = x_all[idx].to(device)
            y = y_all[idx].to(device)
            out = net(x)
            loss, at = 0, 0
            for h, size in enumerate(LEARNT):
                loss = loss + nn.functional.cross_entropy(out[:, at : at + size], y[:, h])
                at += size
            opt.zero_grad()
            loss.backward()
            opt.step()
            total += float(loss) * len(idx)
        print(f"  epoch {epoch + 1}/{args.epochs}: loss {total / n:.4f} ({time.time() - began:.0f} s)", flush=True)
    return net


def scores_of(net, views, device, torch):
    out = []
    with torch.no_grad():
        for first in range(0, len(views), 65536):
            out.append(net(torch.from_numpy(views[first : first + 65536]).to(device)).cpu().numpy())
    return np.concatenate(out) if out else np.empty((0, sum(LEARNT)), np.float32)


def softmax(s):
    e = np.exp(s - s.max(axis=1, keepdims=True))
    return e / e.sum(axis=1, keepdims=True)


def pc(a, b):
    return 100.0 * a / b if b else float("nan")


def score(picks, move, jump, fire):
    t_move, t_jump, t_fire = picks[:, 0], picks[:, 1] == 1, picks[:, 2] == 1
    return {
        "move_exact": pc((move == t_move).sum(), len(picks)),
        "jump_exact": pc((jump == t_jump).sum(), len(picks)),
        "jumps_found": pc((jump & t_jump).sum(), t_jump.sum()),
        "fire_exact": pc((fire == t_fire).sum(), len(picks)),
        "fire_found": pc((fire & t_fire).sum(), t_fire.sum()),
    }


def main():
    p = argparse.ArgumentParser(description="Train the keys model from keys rows files.", fromfile_prefix_chars="@")
    p.add_argument("rows", nargs="+", help="keys rows files (a game each) or folders of them")
    p.add_argument("--out", required=True, help="the weights file to write (.genet)")
    p.add_argument("--held", type=float, default=0.2, help="the share of games held out")
    p.add_argument("--epochs", type=int, default=25)
    p.add_argument("--width", type=int, default=256)
    p.add_argument("--depth", type=int, default=3, help="hidden layers")
    p.add_argument("--batch", type=int, default=4096)
    p.add_argument("--lr", type=float, default=1e-3)
    p.add_argument("--device", default="auto", help="auto, cpu, mps or cuda")
    p.add_argument("--seed", type=int, default=1)
    p.add_argument("--all", action="store_true", help="after scoring, train again on every game for the net written")
    p.add_argument("--report", default="", help="write the held-out numbers here as JSON")
    args = p.parse_args()

    import torch

    torch.manual_seed(args.seed)
    device = args.device
    if device == "auto":
        device = "mps" if torch.backends.mps.is_available() else "cuda" if torch.cuda.is_available() else "cpu"

    paths = []
    for r in args.rows:
        if os.path.isdir(r):
            paths += sorted(os.path.join(r, f) for f in os.listdir(r) if f.endswith(".gerows"))
        else:
            paths.append(r)
    games = load(paths)
    if not games:
        sys.exit("no keys rows read. Next: secli bots keys train <folder of paired recordings>")
    trained = [g for g in games if not held_game(g[0], args.held)]
    held = [g for g in games if held_game(g[0], args.held)]
    if not trained or not held:
        sys.exit(f"{len(games)} games are too few to hold whole games out. Next: pair more recordings")
    tv = np.concatenate([g[1] for g in trained])
    tp = np.concatenate([g[2] for g in trained])
    hv = np.concatenate([g[1] for g in held])
    hp = np.concatenate([g[2] for g in held])
    print(f"{len(trained)} games trained on ({len(tv)} stretches), {len(held)} held out ({len(hv)}); {device}", flush=True)

    net = train(tv, tp, args, device, torch)
    s = scores_of(net, hv, device, torch)
    pm, pj, pf = softmax(s[:, :9]), softmax(s[:, 9:11]), softmax(s[:, 11:13])
    move, jump, fire = pm.argmax(1), pj.argmax(1) == 1, pf.argmax(1) == 1
    sim = score(hp, hp[:, 3] % 9, hp[:, 3] >= 9, hp[:, 4] == 1)
    model = score(hp, move, jump, fire)
    sure_truth = hp[:, 5] == 1
    st = hp[sure_truth]
    sim_sure = score(st, st[:, 3] % 9, st[:, 3] >= 9, st[:, 4] == 1)
    model_sure = score(st, move[sure_truth], jump[sure_truth], fire[sure_truth])
    sure = pm.max(1) * pj.max(1)
    kept = []
    for least in SURE:
        k = sure >= least
        kept.append({"least": least, "kept": pc(k.sum(), len(k)), "move_exact": pc((move[k] == hp[k, 0]).sum(), k.sum())})
    print("held-out games:", ", ".join(os.path.basename(g[0]) for g in held))
    print(f"{len(hv)} held-out stretches, {int(sure_truth.sum())} of them with sure truth")
    print(f"{'guesser':<20}{'move':>8}{'jump':>8}{'jumps found':>13}{'fire':>8}{'fire found':>12}")
    table = (("search", sim), ("model", model), ("search, sure truth", sim_sure), ("model, sure truth", model_sure))
    for name, r in table:
        print(f"{name:<20}{r['move_exact']:>7.1f}%{r['jump_exact']:>7.1f}%{r['jumps_found']:>12.1f}%{r['fire_exact']:>7.1f}%{r['fire_found']:>11.1f}%")
    for k in kept:
        print(f"  sure >= {k['least']:.2f}: {k['kept']:.1f}% kept, move exact {k['move_exact']:.1f}%")
    if args.report:
        with open(args.report, "w") as f:
            json.dump({"games_trained": len(trained), "games_held": len(held), "stretches_trained": int(len(tv)),
                       "stretches_held": int(len(hv)), "stretches_held_sure": int(sure_truth.sum()),
                       "search": sim, "model": model, "search_sure_truth": sim_sure,
                       "model_sure_truth": model_sure, "kept": kept,
                       "held": [os.path.basename(g[0]) for g in held]}, f, indent=1)

    if args.all:
        print("training again on every game", flush=True)
        net = train(np.concatenate([tv, hv]), np.concatenate([tp, hp]), args, device, torch)
    layers = []
    for m in net:
        if isinstance(m, torch.nn.Linear):
            layers.append([m.weight.detach().cpu().numpy(), m.bias.detach().cpu().numpy(), False])
        elif layers:
            layers[-1][2] = True
    write_net(args.out, KEYS_VIEW, tv.shape[1], [tuple(layer) for layer in layers])
    print(f"wrote {args.out}")


if __name__ == "__main__":
    main()
