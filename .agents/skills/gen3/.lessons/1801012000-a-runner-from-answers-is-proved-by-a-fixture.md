---
title: A mechanism built from the clean room's answers alone is proved by a fixture lab of its own
date: 2026-12-20
scope: kits/gen3/level_script.hpp
concepts: [level-script, clean-room, fixture, lab, run-id, done-not-yet]
---

With no game of ours using the level scripts yet, the kit's runner was held by a lab over a fixture
text (`gen3-script`: two blocks calling each other, waits, an event mid-wait that ends at once, a
pain range) whose table lists every action with its frame time. The subtle rules all came from the
answer's wording and each got a row: the saved place is restored WITH its run id when the new event
ends in its first call (so a block triggering itself sees "not yet" only when a new event took
over); a wait ends strictly after its time; an action's argument is the rest of its line, so a
closing brace must stand on a line of its own. Write such a fixture before the game's module moves
onto the kit, so the module's move shows only its own differences.
