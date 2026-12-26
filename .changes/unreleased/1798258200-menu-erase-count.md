---
type: Fixed
title: A menu's text row takes every BACKSPACE of a slow frame
---

`ge::ui::MenuInput::erase` is now how many times BACKSPACE was pressed this frame, not whether it was: a text row takes that many characters off its end before the typed text is added. `erase = true` still takes one.
