---
title: A held model's first frame is not its rest, and what the rules send at 10 Hz is drawn between
date: 2026-12-02
scope: games/shooters_edge/q2/client/q2_adapter.cpp, games/shooters_edge/view/hand.cpp, games/shooters_edge/client/held.cpp, games/shooters_edge/client/world_fx.cpp
concepts: [muzzle, find-muzzle, raise-frame, idle-frame, aim-hand, gun-sway, sway-between, rail-start, window-recipe]
---

Three things made Quake II's rail line leave from under the picture while the lab's stayed right.
`viewmodel::find_muzzle` reads a model's first frame, and a Quake II view model's first frame is
the raise, the gun still below the picture: find the muzzle on the weapon's idle frame (the one
after its last fire frame). `step_hand` placed the muzzle before the adapter set the frame the
rules' hand is on, so the muzzle sat on last frame's pose: anything a caller changes on a
`HandFrame` after `step_hand` is followed by `view::aim_hand`. And a beam that stays in the world
(a rail, a trail) keeps the start it left the gun at; only a beam held in the hand follows the
muzzle each frame, or the gun's kick drags the line with it. The lab's picture was a frame after
the shot with no kick yet, so it passed: the real window (`window-recipes`, `cr_enabled 1`, `map
dm3`, `+attack`) showed all three. The same holds for anything the rules send at their own rate
(the gun's sway): draw it between two sent values (`sway_between`), and chart sent against drawn
(`se-q2-weapon-fx --held=1 --walk=N`) rather than judging a still.
