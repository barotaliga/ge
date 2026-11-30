---
title: The boxed-in search flies at the server's gravity, tries the plan's out-of-reach steps first, and runs while doors are hoped open
date: 2026-11-30
scope: plugins/shooterbots/nav_breakout.cpp, plugins/shooterbots/way_parts.cpp, plugins/shooterbots/way_through.cpp
concepts: [boxed-in, break-out, low-gravity, e1m8, hopeful, wanted-landings, give-up-clock]
---

- The nav's graph is proven at gravity 800 (`MapNav::move`), but e1m8's server runs at 100. The
  button that opens its bars sits on a ledge 256 over the floor, so the graph never reached it.
  Building the whole graph at 100 made the run worse (4 kills against 9): the pilot flew long,
  floaty jumps everywhere. Only the boxed-in search takes the server's gravity. Its heights
  go with the jump's rise (jump_speed² / 2g, 0.8 of it), and the proof's time limit scales by
  800 / g. A jump at 100 flies over five seconds, and the 2.5 s limit stopped every proof in
  mid-air at z 417.
- The hope (`hopeful_until`) starts after 5 s with nothing to do, so the idle clock never reached
  the 15 s boxed-in threshold. On e1m8 the bot was hoped through the bars every 25 s for eleven
  minutes. Each hope now asks for a break-out too, at most every `kWayBoxed_s`.
- The nearest landings first spent all 32 tries on floors stacked straight over another (0
  across, with a ceiling between). Now a pair whose straight line up and across is not clear in
  the live world is skipped without spending a try. The plan's out-of-reach button, key and
  trigger nodes (`NavBreakoutSettings::wanted`) get a few tries each before the rest. On e1m8
  that found the ledge (9 → 15 kills). The key's pedestal is still out of reach.
- On the 22-map set only e1m8 changed, because the break-out runs only when he is stuck.
- Per-situation give-up clocks were tried twice more: leaving a step once its way stops getting
  shorter. The plan's way cost is not the pilot's route, so on e1m5 he gave up while walking a
  160-node route. Pausing the clock in fights and lift waits still cost two finishes. The patch
  is kept as way-stall-deadline-wip.patch in the shared patches folder.
