Status: done
Milestone: **A game's menus run**: which menus are open and on top, the item under the pointer, keys and the mouse, scripts performed, fades and moves over time, over the menus M77al reads
Exit: a stage over a `MenuSet` that takes keys and the pointer, performs the language's own script words and hands the game's to it; the notebook and the main menu driven headless
Labs: gen3-menu (a `--keys` walk)

**Built (2026-12-22).** `kits/gen3/menu_stage` (`MenuStage`) runs the menus of a `MenuSet`: opens
and closes them with their scripts, keeps each menu's focus, takes the pointer and the keys, and
steps fades, moves and orbits once a frame. It performs the language's script words itself and hands
any other to the game with what follows it (`MenuHost::word`, `MenuArgs`). Lists scroll and choose by
click, key, held arrow and dragged thumb; sliders, choices, typed texts and key binding change
settings through the game. What the games of the generation do differently (names with a star, the
side keys, the middle button, a click on another menu, Enter in a text) are switches in `MenuRules`;
`Menu::modal` and `MenuItem::keeps_setting` are for a game's own words to set. The shipped main menu
fades in, lights the item under the pointer and by key, and asks before it quits; the notebook opens
to a page and its buttons ask the game for the next.

Next: the game's own words and pages, in its module.
