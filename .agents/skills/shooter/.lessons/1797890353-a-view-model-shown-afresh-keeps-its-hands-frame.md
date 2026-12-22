---
title: Under another game's weapons, `weaponframe` 0 is not a resting weapon
date: 2026-12-21
scope: games/shooters_edge/q1/server
concepts: [remix, cr-items, weaponframe, view-model, raise, weapon-show, ammo, q2-arms]
---

Quake's rules write `weaponframe` 0 whenever the held weapon is shown afresh (ammunition taken, a
pack, a shot ended), because Quake's view models rest on frame 0. Quake II's frame 0 is the bottom
of its raise, out of sight, so under `cr_items q2` each of those writes blinked the weapon out
until its hand's next step. A write to `weaponframe` in the shared rules goes through
`q2_hand_frame`, and a test that watches the frame checks every server frame, since the fault
lasts under a tenth of a second.
