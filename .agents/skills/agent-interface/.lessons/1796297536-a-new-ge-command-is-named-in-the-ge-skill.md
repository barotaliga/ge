---
title: A new ge command needs its line in consumer-skills/ge/SKILL.md and a consumer skill in its catalog row
date: 2026-12-03
scope: engine/cli/ge/commands.cpp, consumer-skills/ge/SKILL.md
concepts: [cli, catalog, consumer-skills, cli-commands-test]
---

`tests/cli_commands_test.cpp` fails a catalog row whose `skill` is not a directory under
`consumer-skills/` (the engine's own skills such as `gpu` do not count), and fails when
`consumer-skills/ge/SKILL.md` does not mention the command's first word. Add both with the row:
pick the consumer skill whose loop the command serves (`ge shader sizes` went to `perf`) and add
its lines there too.
