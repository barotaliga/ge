---
title: A new skill's lessons folder must hold a file, or CI's agents-check fails
date: 2026-12-18
scope: .agents/skills/gen3
concepts: [skill, lessons, agents-check, git, new-kit]
---

`tools/check-agents.sh` requires every skill to have a `.lessons/` folder. Git does not track an
empty folder, so a skill added with only `SKILL.md` passes `make agents-check` in the checkout that
made the folder and fails in CI's fresh clone. Commit a first lesson, or a `.gitkeep`, with the new
skill. When renaming a game's names into a kit's namespace with a regex, also check three things:
constructors keep their `Class::` qualifier, namespace aliases that become unused are dropped, and
the replacement never runs inside comments or `ge:` tags.
