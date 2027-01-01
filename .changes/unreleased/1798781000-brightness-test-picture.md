---
type: Added
title: A brightness test picture for menus, and a word for one value of a slider
---

`ui/brightness.hpp` draws the picture a player sets the brightness by: marks a little lighter than
black and a little darker than white, a scale of greys and a dim passage, each colour through the
game's own tone, so the slider moves it as it moves the game, on HDR displays too.
`render::grade_through` is that tone for a game that grades by the post pass's table. A menu row can
draw its picture live (`Item::paints`), and a slider can say a word at one value (`Item::word`:
"Off" at 0).
