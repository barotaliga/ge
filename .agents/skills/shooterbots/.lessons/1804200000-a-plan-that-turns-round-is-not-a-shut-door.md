---
title: Print the pick before blaming the door he turns round at
date: 2026-12-24
scope: bot/brain/way_through.cpp, bot/brain/way_gates.cpp, kits/shooterbots/nav_harm.cpp
concepts: [quake, campaign, way, exit, brief, key-door, beam, jump, e4m2, measure]
---

On e4m2 he opened the last gate with his key and went back across the map. The gate read as open and
the exit as reached in every plan: what turned him was `way_brief_step`, which hurries to whatever
lies the other side of a door that shuts again, and a key's door never does. Print `from`, `barred`,
the exit's `reached` and the pick after each stage that may replace it, in that order.
A jump a proof lands is not a jump he lands: with 2 units of beam under the box the proof holds and
he slides off. Price the landing (`nav_mark_beams`), and offer the one long jump beside the chain.
Judge such a map by where the runs lose their time (frames), never by kills on one seed.
