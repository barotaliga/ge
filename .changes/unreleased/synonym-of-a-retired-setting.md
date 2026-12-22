---
type: Fixed
title: A game's own name for a setting works after a variable of that name was removed
---

A console variable made with `set` and then removed no longer blocks its name: a game loaded afterwards can use the name for one of its settings (`Cvars::add_synonym`), and `find`, `set` and a query by it reach that setting.
