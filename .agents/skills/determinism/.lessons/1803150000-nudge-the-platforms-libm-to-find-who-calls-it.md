---
title: A digest red on the Mac alone: nudge the system's libm on Linux and see whether it moves
date: 2026-12-23
scope: tools/check-libm.sh, games/shooters_edge/games/rtcw/server, tests/digests
concepts: [libm, cross-platform, mac, digest, ld-preload, nm]
---

- `nm -D --undefined-only <lab executable> | grep -E ' (sin|cos|hypot)'` names the platform calls that got in. A
  small preloaded library that returns the next float for each of them moves the digest when a match reads one,
  and leaves it when none does: a proof without a Mac.
- `make libm-check` reads `games/*/server`, not a game module's own `games/*/<id>/server`, so it did not see these.
- Every count equal and only a sum of distances a hair off is a last-bit difference, not an order of calls.
