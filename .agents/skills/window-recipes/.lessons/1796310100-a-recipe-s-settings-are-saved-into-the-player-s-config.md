---
title: A recipe's set and +set lines were saved into the player's config when the window quit
date: 2026-12-03
scope: .agents/skills/window-recipes/scripts/run.sh, engine/console
concepts: [recipe, cfg-save, config, player-settings, screenshot]
---

Recipes that toggled `r_lightmap`, `r_rebake`, `intensity` and `cl_gun` to take pictures left
them in the player's `config.cfg`: the window saves every archived setting as it quits, the
recipe's own included. A picture with other settings belongs to `se-client` or the demo export
(`game-pictures` skill); a recipe that must change one sets the player's value back before `quit`.
