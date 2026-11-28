---
type: Added
title: Variables, functions, conditions, blocks and bindif in configs
---

A config can now keep values in variables (`var count 0`, `var count = count + 1`), define functions over several lines (`func best(a, b) { ... }` with `return`), name a test with `cond low %health < 30` and use it as `if low { ... } else { ... }`. Blocks in braces run over as many lines as they need, for `if`, `else`, `alias` and `func`. Expressions can call `min`, `max`, `clamp`, `abs`, `len`, `lower`, `contains` and `exists`. A function runs at once and never waits, and one that calls itself forever is stopped. `bindif mouse1 (ready == 1) +attack else +jump` picks a key's command as it goes down, and lets go of the right button when it comes up. A script can read the game: `if (health < 50 and has_weapon(7)) { ... }`, `quad`, `armor_type`, `can_fire(7)`, `random(1, 6)` and more; under a strict ruleset a line that read them runs only the team's commands, as with the team macros. Classic configs read exactly as before.

`secli script help` prints how the language works, and `script help values`, `functions`, `commands` and `rulesets` list what the game you play offers and what each ruleset limits; add `--json` to hand it to an agent writing your config.
