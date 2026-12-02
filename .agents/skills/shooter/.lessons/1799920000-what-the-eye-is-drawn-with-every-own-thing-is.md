---
title: Whatever hangs off the local player is drawn where his eye is drawn, not where the server has him
date: 2026-12-02
scope: games/shooters_edge/client/world_fx.cpp, games/shooters_edge/client/present.cpp, games/shooters_edge/client/model_lerp.cpp, games/shooters_edge/labs/gpu_se_own_shadow_lab.cpp
concepts: [own-shadow, shadow-jitter, self-figure, eye-lerp, model-lerp, lerp-move, one-tic-behind]
---

The player's own shadow shivered because his unseen figure (`FxFrame::self`) skipped `lerp_models`:
it is not among the placed models (he is never drawn in his own eyes), so it was read raw off the
server's newest state while the eye is drawn between the last two, one server frame behind. The gap
between them is a share of a server frame that changes with every picture (0 to 4.4 units at a
run), and the shadow magnifies it. Anything placed from the local player (his shadow's caster, his
figure from behind, a ripple he wades) takes the place the eye takes: add it to the same lerp
call, under his own entity, and check it against `FrameView::eye` (the `se-own-shadow` lab's
`lead` and `jitter`), not against the server's origin.
