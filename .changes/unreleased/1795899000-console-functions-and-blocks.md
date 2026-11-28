---
type: Added
title: Variables, functions, conditions and blocks in configs
---

A config can now keep values in variables (`var count 0`, `var count = count + 1`), define functions over several lines (`func best(a, b) { ... }` with `return`), name a test with `cond low %health < 30` and use it as `if low { ... } else { ... }`. Blocks in braces run over as many lines as they need, for `if`, `else`, `alias` and `func`. Expressions can call `min`, `max`, `clamp`, `abs`, `len`, `lower`, `contains` and `exists`. A function runs at once and never waits, and one that calls itself forever is stopped. Classic configs read exactly as before.
