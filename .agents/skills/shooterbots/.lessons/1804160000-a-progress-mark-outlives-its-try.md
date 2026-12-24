---
title: A best-so-far kept on the pilot must be reset when the try starts over
date: 2026-12-24
scope: bot/brain/pilot.cpp, bot/brain/swim.cpp
concepts: [ladder, stuck, best, progress, false-proof, swim-exit]
---

"No nearer for a while: give up" reads a best that lives on the Pilot. The same link taken twice (a
ladder climbed, fallen from, climbed again) kept the first try's best, so the second was given up in
mid climb at full speed. Reset it when he is far behind the best, not only when the link changes.
The same shape in a proof: "within 24 units of the node" is not "standing on it"; a swimmer bobbing
under a bank passed. Prove the state the link promises (feet on the ground), then its time.
To see which branch emptied a route, print where the route is planned, not where it is found empty.
