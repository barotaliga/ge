---
title: A new skill's empty .lessons folder passes agents-check here and fails it in CI
date: 2026-12-31
scope: .agents/skills
concepts: [new-skill, lessons, gitkeep, agents-check, ci]
---

`check-agents.sh` looks for the folder on disk. An empty folder is not in the commit, so the check
passed in the checkout that made it and failed on a fresh one. Put the first lesson (or a
`.gitkeep`) in it before the first push, and see it with `git ls-files .agents/skills/<name>`.
