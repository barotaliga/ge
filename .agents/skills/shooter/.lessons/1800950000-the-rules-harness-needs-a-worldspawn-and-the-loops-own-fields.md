---
title: A test on the classic rules needs a worldspawn in the map, the map kept alive, and the loop's own fields
date: 2026-12-04
scope: games/shooters_edge/rules, games/shooters_edge/server, tests
concepts: [remix, arsenal, q3-arms, qc-server, test-harness, worldspawn, edict-fields, blow-push, hit-set]
---

Three things cost a round each when staging the classic rules (`make_qc_server`) on a map built
in the test:

- **The arsenal's rows are read at worldspawn.** A map with no `worldspawn` entity, or a
  `MapSpec` whose `entities` text is left empty (set it from the map's `entity_text`), never runs
  the rules' precache: the rows stay empty and no worn weapon fires, with no error.
- **The server traces through the `MapSpec`'s brushes** after `load_map` returns: keep the spec
  alive beside the server (the sanitizer names a freed map on the first shot otherwise).
- **Place, speed and health are the loop's** (`sv.edicts[1 + slot]`): a write to the program's
  copy of them is overwritten before the rules read it. Items and ammunition are the program's
  (`progs::entity_field`).

A weapon another game brings and the rules fire picks its push with the blow's mode
(`g_q2_blow`): beside "by the set along the line" and "from a blast's middle", a missile's own hit
pushes along its flight, which the missile's place at the touch does not give (it gave 294 units a
second where 500 was due).
