---
title: On a person's own machine a recipe's window opens on their desk, with the title's menu over whatever it plays
date: 2026-12-04
scope: .agents/skills/window-recipes/, games/shooters_edge/client/window/main.cpp
concepts: [recipe, macos, metal, window, main-menu, playdemo, screenshot, quake3, clang-format]
---

Run on the maintainer's Mac (Metal, a release build), not in the container:

- **The person sees the window.** It opens over their work, on the title's menu, and a `playdemo`
  or `map` typed by the recipe closes that menu itself (it once stayed up until `menu_press
  escape`; pressing it now would open the menu again). Say in the thread that a recipe is about to run and what it will show,
  or the first report of it is theirs.
- **A release build needs short sleeps**: the packs' recording is drawn 20 s after `playdemo`, a
  joined match 45 s after `map`, where the container's debug build wants minutes.
- **Freeze with `pause`, never a tiny `demo_speed`.** `pause` typed while a recording plays
  stops it and `pause` again resumes. `demo_speed 0.001` is slow, not still: the sky's clouds
  kept scrolling and the view drifted across each look's reload, and a sky that differed between
  two pictures was reported as a quality's fault when it was only the clouds.
- **Many pictures on one sheet**: `ffmpeg -pattern_type glob -i 'name-*.jpg' -vf
  "scale=426:240,tile=6x4" sheet.jpg` (no ImageMagick or Pillow on the machine).
- **`make fmt-check` is red there on a file main holds** when Homebrew's clang-format is a later
  patch of CI's major (18.1.8 against CI's): judge the format gate by your own files only
  (`clang-format --dry-run --Werror <files>`), and do not reformat the file it names.
- **Run a touched lab's smoke digest yourself there**: `build/release/labs <id> --smoke --quiet
  --check-digests=tests/digests`. The precheck on that machine passed two changes that moved a
  lab's digest, and main went red on Linux; the digest it prints is the same on both machines.
- **After a shader changes, make every world's pipelines on the Mac**:
  `games/shooters_edge/labs/pipelines-check.sh --q1=<id1> --q2=<baseq2> --q3=<install>` loads each
  game's world a look at a time and prints what Apple's compiler refused (a minute, release).
