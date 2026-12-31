---
title: A stand-in "at rest" hid that the game's frame was never asked; score with entities drawn too
date: 2026-12-04
scope: games/shooters_edge/client/world/world_draw.cpp, games/shooters_edge/client/world/world_models.cpp, games/shooters_edge/games/q3/labs/gpu_se_q3_world_lab.cpp
concepts: [classic-picture, brush-models, doors, lifts, movers, place-brush-models, at-rest, stand-in, rules-runner, se-q3-world, pixel-match, entities-drawn, model-list]
---

Holding the window's classic picture of every Quake III Arena map to the original found a bug
the first eighteen views could not show:

- **A fallback that looks right in a lab can be the only path the game has.** The classic
  picture stood a map's doors and lifts "at rest until a game places them", and nothing ever
  placed them: the frame's own list (`FxFrame::models`) went to the modern look's renderer and
  never to the materials' draw. Every lab picture looked right because a lab has no game. When
  a stand-in is written for "until the real thing arrives", write the test or the lab that
  proves the real thing arrives in the same PR.
- **Score against the original WITH its entities drawn, not only the map alone.** The map-alone
  frames (`shots.sh ... world`) cannot tell a lift at the wrong height from a lift left out;
  the frames with entities (`all`) can. A view that parts by 5 to 10% in one block is a mover,
  not a material.
- **"At rest" is not where the map built it.** A platform is built at its top and rests at its
  bottom; a train starts at its first corner; a bobbing platform is wherever the clock has it.
  Only the rules know, so the lab runs the game's own rules to the view's moment
  (`sv::q3_runner`, a player set at the view as the original's shot was staged, his commands
  sent so triggers see him) and hands the frame what they hold, through the client's own
  sorter. That is the game's path in miniature, and it measures the rules' movers too.
- **A list that grows needs a rule for what it does not name yet.** A recording's model list
  gains `*N` the first time a mover is seen, and the world is read again after. Hiding every
  brush model no entity holds would hide a newly seen door until that read lands; a model the
  list does not name stays at rest, one it names and no entity holds is left out.
