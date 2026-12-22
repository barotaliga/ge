Status: done
Milestone: **A menu's pieces on the screen**: the pictures a HUD or menu names, found once through a game's files and scripts, and the 640 x 480 field on a screen of any shape, for every game on the third generation's kit
Exit: Quake III Arena's HUD and the menus' lab draw through the kit; each part is callable alone; tests on wide, tall and 4:3 screens
Labs: gen3-menu (`--wide`, `--high`, `--stretch`)

**Built (2026-12-22).** `kits/gen3/picture_book` finds a name once: the material a script gives it,
else the picture file, opened as the game hands in (`classic/picture_opener` opens a classic game's,
enhanced copies in their place). A script now says what becomes of the caller's colour in all three
ways: taken, white and lit by the gain, or the default light, which Quake III Arena's HUD tinted
before. `kits/gen3/screen_field` places the field: stretched, or in shape with things held to a side;
what fills the field's height fills a tall screen, and a page may be kept together on one.
`kits/gen3/menu_show` draws a menu's pieces through both and hands the game's own to it in their
turn. Quake III Arena's HUD and the `gen3-menu` lab lost their own copies.

Next: the next kit ask of a game on the generation.
