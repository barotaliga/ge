---
title: Join changes are tried against three server programs, and at the default rate
date: 2027-01-02
scope: kits/gen3/client_end_impl.hpp
concepts: [real-servers, quake3e, rate, game-state, fetch]
---

A public server whose `version` says `Q3 1.32e` runs Quake3e, neither the original program nor
ioquake3 (`getstatus` names it: ask for that line first). Nix's public cache has it built
(`nix-store -r` of the store path hydra.nixos.org lists for `quake3e`; `lib/quake3e.ded.x64`). Start it
with `sv_lanForceRate 0`, or loopback ignores `rate`, and put 20 to 200 ms and some loss between: what
goes wrong at 3000 does not show at 25000. A window on a software GPU is too slow to judge by: drive
`q3_net_client.hpp`'s end alone from a few lines of C++ over a UDP socket.
