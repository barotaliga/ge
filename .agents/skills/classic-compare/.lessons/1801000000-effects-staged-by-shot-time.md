---
title: Stage a weapon effect in the original by firing on `--cmd "+attack"` and sweeping `--shot-at`; ours by `se-weapon-fx --blast-times`
date: 2026-12-14
scope: games/shooters_edge/app/classic_particles.cpp, games/shooters_edge/app/effects.cpp, games/shooters_edge/labs/gpu_se_weapon_fx_lab.cpp
concepts: [weapon-effects, explosion, blood, specks, se-weapon-fx, agentshot, shot-at, timing, damage-flash]
---

The original's `agentshot.py` fires with `--cmd "+attack" --fixed --settle 1` and draws at a
server time with `--shot-at T`. The shot's moment is not given: sweep `--shot-at` 20 ms apart,
find the first frame with the blast (Quake e1m1, `--pos 64 576 24 --angles 2 0 0`: a wall 150
units ahead, the blast at about 1.59 s), then take the original at blast + N ms and ours with
`se-weapon-fx --at=<the same origin,yaw,pitch> --blast-times=N,...`; the two line up frame for
frame (sprite frames, the specks' ramps).

Traps:

- **The lab's player takes his own blast's damage**, the original runs in god mode: a near blast
  turns our whole picture red (the damage flash). `--god=1` keeps it off.
- **A lab's classic side is `r_quality 0`, never `vid_classic 1` alone.** Without the quality
  table on its console (`menu::add_quality`), `vid_classic 1` keeps the cache's enhanced textures,
  and with them the GL path, its light cap and the modern sky: a far room hazed blue and a blast's
  light stuck at half the original's. `se-weapon-fx` had it so until 2026-12-14; check that a
  picture lab takes the software path (`soft_scene`) before comparing a light.
- **`--renderer gl`** (`glquake`) runs on the Mac too: compare `vid_ref gl` and `gl_flashblend`
  against it, not against the software renderer.
- **The original's blood off a monster is the single-player kind** (8 drops a pellet, thrown
  along it); ours with `--target=1` is a match's (20 drops a pellet, hanging). Compare the
  squares and the reds, not the count or the drift.
- `+attack` held fires again after the reload: keep the moments inside the first 0.8 s.
