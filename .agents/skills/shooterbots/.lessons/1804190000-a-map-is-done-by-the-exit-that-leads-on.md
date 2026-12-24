---
title: A map counts as finished only by an exit that leads on
date: 2026-12-24
scope: bot/q2/runs/q2_unit.cpp, bot/brain/buttons.cpp, kits/shooterbots/nav.cpp
concepts: [quake2, campaign, unit, exit, count, sweep, button, lift, measure]
---

Ten of the "33 of 39" Quake II maps out were left by the door the party came in through. Check what
an end means before counting it: `se-q2-unit` now says "out back" (`UnitMap::back`) for them.
A button's node must be one where the body can stand and press: one inside the furniture has no
links (mine4), one on the desk's top is over a button pushed from the side (`kStoodOn`).
A lift that stands raised until called down is walked onto at its top (`nav.cpp`, `sinks`): jail1's
exit button is in such a car.
