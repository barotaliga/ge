---
title: A topic of the player's skill is one file with a `topic:` line
date: 2027-01-01
scope: engine/cli/game/skills.cpp, cmake/EmbedTopics.cmake, consumer-skills/*
concepts: [install-skills, player-skills, consumer-skills, secli, topic]
---

`secli install-skills` writes one skill whose index comes from the topics' front matter. Write the topic
once, naming programs `<game's CLI>` and `<game's program>`, with only what the built programs can do. It may
name no `docs/` page and no `ge` command; `skill_faults` greps for both, and it also catches them in command
summaries, since the CLI's own topic is written from those.
