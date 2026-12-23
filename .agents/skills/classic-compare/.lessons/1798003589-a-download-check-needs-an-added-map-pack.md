---
title: Check packs and downloads with an added map pack, a spare pack, and a client built to pass the check
date: 2026-12-23
scope: games/shooters_edge/rtcw/net/rtcw_packs.hpp, games/shooters_edge/rtcw/labs/se_rtcw_interop_lab.cpp
concepts: [pure-server, download, packs, sv-pure, se-rtcw-interop, original]
---

- **The pack**: an existing map copied under a new name into its own `added.pk3`, given to the server
  alone. The original renames a pack it does not like (`zz_*` became `mp_*` and was not mounted): use
  a plain name.
- **The original's client** built from source is always put out by a server that checks, because its
  programs do not come from a pack. A throwaway copy that opens the two programs in `mp_bin.pk3`
  before its proof passes, as the shipped one did; the plain build is the client that must be put out.
- **Try a spare pack** in the client's folder as well: it found a fault no test had (ours proves it,
  the original's leaves it out).
- `server download main/pak0.pk3` in the lab's script asks for one of the game's own packs by hand.
- Run the same clients on both servers; the original's reads the level twice as slowly, so give it 115 s.
