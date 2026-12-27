# Menus and HUDs of the games: what cost a round, by subject

Folded from the skill's lessons on 2026-12-27.

## A game's own menu look (`MenuTable::look`)

- Lay out and draw in two steps, so a test reads the layout with no art and the hit boxes are the
  layout's rectangles. A lab of a look takes a fixture when no pack is given.
- **The table**: a game's rows first, then every row of `entries()` whose page it does not define; a page
  id it defines replaces the shared one whole. `Entry::bit` toggles one bit, `Entry::bind` makes a key row.
  Compare a table by `&game_table(t)`, never `&t` (a script's table is read over it). Two bit rows of
  one cvar take ids `cvar.bit`.
- **Rows' kinds on NEW GAME**: `Target::server` is `sv <cvar>` at START, `client` is set when turned, `host` is
  the window's own hosting. A console word through `Args::rest` keeps its quotes. A text cvar is added with
  `CvarKind::text`.
- **A page's own letters** come through `MenuInput::letter`; W, A, S, D stay navigation. Set the cvar
  through the console, not the bound field.
- **A page filled from data** must fill when `show` opens it directly (a bind, a lab), not only from its
  menu row. Its list may grow under it: hold the selected row only once the player has moved, and keep the
  old list alive while rows point into it.
- **Widths**: the classic look holds 22 glyphs of label and 12 of value. A list that can grow scrolls;
  test every step of a 40-row list against the foot's box. Run a list page over a real install before
  calling it done.

## Letters and tags cut from a pack

- Cut letters by whose ink a pixel is (bright parts by their middle, shadows by the nearest bright pixel),
  never as rectangles; grow the rim after piecing. Prototype on the pack's pictures in a script, on magenta.
- Quake II's tags are cells of one 17 px pitch, 32 px high, edge to edge: shade every piece to the darkest
  tag. A missing banner is one banner's frame stretched, the letters on top (`banner_title`).
- A proportional sheet with no table is cut by its columns of ink (`cut_letters`).
- An enhanced sheet snaps to the classic 8 px cell (`snap_h`) and samples the finer one by area.

## Pictures in the draw list

- `Box::uv` is in the image's pixels and defaults to EMPTY: a box with only `image` draws nothing.
- A picture whose pixels change bumps `Image::revision`, or the old upload stays.
- One drawn on the CPU each frame is capped in size and rate. A small turning model goes through the
  drawer the module has (`draw_q3_banner`), never a pass a stage.
- Look a name up as a material first and a file second. A script's plain white ignores tint and fade and is
  twice as bright in the full-screen game: the gain goes in the box's fill and clamps after the blend.

## HUD

- A new element is registered `show = false` in every look, or it moves every digest and quality 0.
- A pack's guns and items ride `Status::items` whole; 0 keeps the old drawing. The pickup flash needs
  history: a lab fills the HUD once and waits 1.5 s.
- A game's own frame rides `DemoState::module_view`; keep what a frame does not resend in the reader's play
  state; the screen's memory starts over when the clock runs back or the watched player changes.
- A video export's caption is outside the layout: measure it (`caption_bottom`) and push the element.
- A file read beside the packs is proven only from the window's imported folder (`Profile::loose_files`).
