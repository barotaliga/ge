#!/usr/bin/env python3
# Copyright (C) 2026 the gameengine2 authors (GPL-3.0-or-later)
#
# THE ORIGINAL'S PICTURES OF MANY SPOTS IN ONE RUN (a working-area tool, porting/README.md): what
# shots.sh takes, but the game is started once a map and walked from view to view, so a map's eight
# pictures cost about eight seconds instead of a start each.
#
#   porting/parity/rtcw-look/tour.py <rtcw checkout> <views> <out folder> [--map=M] [--cmd=C ...]
#
# <views> is shots.sh's list. The world alone is drawn: no entity, corona, moving light, particle,
# HUD or held weapon, and the world stands still for each picture. Beside each <name>.png lies
# <name>.json with the eye, the angles and the moment, as the se-rtcw-world lab's --orig reads them.
# --cmd adds a console line (`--cmd="r_wolffog 0"`: the same spots without fog).
#
# A film's map and a multiplayer map are opened as a match, so that no scripted camera takes the
# view; the others as the campaign opens them.
import argparse
import os
import subprocess
import sys

ALONE = ["cg_draw2D 0", "cg_drawGun 0", "cg_coronas 0", "cg_wolfparticles 0", "r_dynamiclight 0",
         "r_drawentities 0"]
START = ("+safe +set con_notifytime 0 +set ttycon 0 +set vid_hidden 1 +set s_initsound 0 "
         "+set com_introplayed 1 +set agent_pregame 1 +set r_fullscreen 1 +set r_mode 3 "
         "+set r_swapInterval 0").split()
# A match begins at its side's menu: an Allied lieutenant who is back within a second, no warm-up.
JOINED = ("+set agent_team ALLIED +set mp_team 1 +set mp_playerType 3 +set g_gametype 5 "
          "+set g_redlimbotime 1000 +set g_bluelimbotime 1000 +set g_warmup 0").split()
JOINED[JOINED.index("ALLIED")] = "b 3 4 0 0"
RUN_SECONDS = 240


def write(folder, name, lines):
    with open(os.path.join(folder, name + ".cfg"), "w") as f:
        f.write("\n".join(lines) + "\n")


def tour(checkout, level, views, out, extra):
    scratch = os.path.join(checkout, "main", "agent")
    os.makedirs(scratch, exist_ok=True)
    tag = "tour_" + level
    as_match = level.startswith(("mp_", "cutscene"))
    first = ["god", "notarget", *ALONE, "noclip", *extra]
    if not as_match:
        first.append("cameraInterrupt")
    write(scratch, tag, first + [f"agent_sleep {800 if as_match else 150} exec agent/{tag}_0.cfg"])
    for i, (name, *spot) in enumerate(views):
        stand = "setpos " + " ".join(spot) + " 0"
        step = f"{tag}_{i}"
        after = f"exec agent/{tag}_{i + 1}.cfg" if i + 1 < len(views) else "agent_quit"
        shot = os.path.join(out, name)
        # Stood twice: the first fall and the areas' doors settle before the world is held.
        write(scratch, step, ["agent_pause 0", stand, f"agent_sleep 12 exec agent/{step}b.cfg"])
        write(scratch, step + "b", [stand, f"agent_sleep 8 exec agent/{step}c.cfg"])
        write(scratch, step + "c", ["agent_pause 1", f"agent_sleep 5 exec agent/{step}d.cfg"])
        write(scratch, step + "d",
              [f"agent_capture {shot}.png {shot}.json", f"agent_sleep 3 {after}"])
    program = "wolfmp" if level.startswith("mp_") else "wolfsp"
    command = ["xvfb-run", "-a", "-s", "-screen 0 1024x768x24", os.path.join(checkout, program),
               *START, "+set", "fs_homepath", os.path.join(scratch, "home"),
               *(JOINED if level.startswith("mp_") else []),
               "+devmap" if as_match else "+spdevmap", level,
               "+agent_when_ready", "exec", f"agent/{tag}.cfg"]
    with open(os.path.join(out, level + ".log"), "w") as log:
        try:
            subprocess.run(command, cwd=checkout, stdout=log, stderr=log,
                           stdin=subprocess.DEVNULL, timeout=RUN_SECONDS,
                           env=dict(os.environ, SDL_AUDIODRIVER="dummy"))
        except subprocess.TimeoutExpired:
            print(f"tour.py: {level} did not end in {RUN_SECONDS} s; next: read {log.name}",
                  file=sys.stderr)
    taken = sum(os.path.exists(os.path.join(out, name + ".png")) for name, *_ in views)
    print(f"{level}: {taken} of {len(views)} pictures")
    return taken == len(views)


def main():
    ask = argparse.ArgumentParser()
    ask.add_argument("checkout")
    ask.add_argument("views")
    ask.add_argument("out")
    ask.add_argument("--map")
    ask.add_argument("--cmd", action="append", default=[])
    said = ask.parse_args()
    checkout, out = os.path.abspath(said.checkout), os.path.abspath(said.out)
    if not os.path.exists(os.path.join(checkout, "main", "pak0.pk3")):
        sys.exit(f"tour.py: {checkout}/main holds no pak0.pk3; next: link the player's packs there")
    os.makedirs(out, exist_ok=True)
    levels = {}
    with open(said.views) as f:
        for line in f:
            words = line.split()
            if len(words) == 7 and not line.startswith("#"):
                levels.setdefault(words[1], []).append([words[0], *words[2:]])
    if said.map:
        levels = {said.map: levels.get(said.map, [])}
    done = [tour(checkout, level, views, out, said.cmd) for level, views in levels.items()]
    sys.exit(0 if done and all(done) else 1)


main()
