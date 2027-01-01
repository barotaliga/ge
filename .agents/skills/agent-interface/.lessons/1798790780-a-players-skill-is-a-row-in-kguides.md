---
title: A player's skill is a consumer skill plus a row in kGuides
date: 2027-01-01
scope: engine/cli/game/skills.cpp, engine/cli/game/module.cmake, consumer-skills/*
concepts: [install-skills, player-skills, consumer-skills, secli, embed]
---

`secli install-skills` carries only what works with the built programs. Write the skill once in
`consumer-skills/<name>/SKILL.md`, naming programs `<game's CLI>` and `<game's program>`, embed it in
`module.cmake`, and add its row to `kGuides`. It may name no `docs/` page and no `ge` command; the
test greps for both, and it also catches them in command summaries, since the CLI's own skill is
written from those.
