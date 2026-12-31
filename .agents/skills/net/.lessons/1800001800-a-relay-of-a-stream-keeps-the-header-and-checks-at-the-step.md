---
title: A relay reading a growing replay stream keeps its header, and a test holds it to the step
date: 2026-12-03
scope: games/shooters_edge/games/q3/net/q3_tv_relay.cpp
concepts: [tv-relay, replay-stream, stream-header, peek-block, late-joiner, delay, rules-step, viewer-check]
---

A game's TV relay takes the engine's node's stream as bytes that grow (`TvClient::fresh`), reads
whole blocks as they complete (`peek_block`, then `next_block`) and plays their chunks on its own
clock.

What cost a round here:

- **`next_block` needs the header's tracks every time**, not only on the call that read the
  header. A reader made new for each update with only its bytes set says a block "names track 1,
  which the header does not list". Keep the `StreamHeader` beside the read offset.
- **A live source has no end**: take `fresh` with `watch.keep = false` and erase the bytes
  already read, or an hour of a match is held twice in memory.
- **A test that holds a viewer's snapshot to the match must record the match at the step**: a
  player's state moves again between two steps of the rules as his own moves come in, so a
  record overwritten at every pass of the core is some milliseconds of movement off the frame
  that was broadcast. Record once when the rules' clock moves, and measure "behind" from the
  clock at that record, not from the rules' time (the two clocks start apart).
- **Check a recording before the socket opens**: a refusal that leaves the face's socket open
  makes the next open on that port fail.
