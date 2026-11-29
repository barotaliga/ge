---
title: A function runs in a buffer of its own, so its queued lines finish inside the call
date: 2026-11-28
scope: engine/console/funcs.cpp, engine/console/lex.cpp, engine/console/script.cpp
concepts: [func, return, call-frame, block, braces, multi-line, buffer-swap]
---

The console's commands queue work rather than run it: an alias's body and an `if`'s branch are
`queue_front`ed. A function must answer a value at once (inside an expression), so `call_func`
swaps the buffer for an empty one (the `past_sleep` pattern), queues the body, dispatches until
it is empty or `return` marked the frame, then puts the caller's buffer back; a `wait` met there
is a fault, never a pause. Blocks are the lexer's: a `{` or `}` counts only as a word of its own
(blank or `;` around it), so `say {red}` and quoted braces stay text and the classic corpus reads
as before; `tokenize` treats a newline as a blank because a block's command holds several lines.
A block's `} else {` must share a line: a newline after the closing `}` ends the command.
A bind whose command is an `if` (what `bindif` writes) is tested in `Console::key` through
`if_branch`, not when the buffer runs it, so the release can name the `+` button the press's branch
took; a bind is saved in double quotes, so a condition's text goes in single ones.
