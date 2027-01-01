---
name: ui
description: "Use for engine/ui and any game's menus, HUD and cards in gameengine2: engine/charset (the bitmap fonts, noise layers and text looks), the immediate-mode 2D layer (paints, the draw list, images, fonts over stb_truetype, the CPU raster), backdrops (colour, gradient, drifting picture, the live scene, scrims), menus as a model and a view (pages, items, focus, events, the responsive layout), the `menu` lab, the play bar (seek bar with markers), the strings table, the HUD readouts and presses, the shell's cards and settings, and the Dear ImGui developer UI."
---

# UI

A game's 2D: the menus (front door, options, pause), the HUD, the cards and the drop-down
console's panel, all drawn by one immediate-mode 2D layer. `docs/architecture.md` § `engine/ui`
is the design; this skill is how to work in it.

**Read [`references/traps.md`](references/traps.md) first**, its section on your subject: a game's own menu look, letters cut from a pack, pictures, the HUD.
Each line there cost someone a round.

## The layer (`engine/ui/`, `ge::ui`)

- **Paints** (`paint.hpp`): straight sRGB colour, linear and radial gradients of up to eight
  stops; `linear_at_angle` takes CSS's angles. The layer blends in sRGB, as UI does.
- **The draw list** (`draw.hpp`): rounded boxes (a paint, an optional image times the paint, a
  border, a feather: 1 px antialiases, 14 px is a soft shadow) and text runs, each under the clip
  in force. Rebuilt every frame; it holds no state.
- **Images** (`image.hpp`): RGBA8 with `lab::Picture`'s layout (move the bytes across), the
  bilinear `sample`, `blurred`, and `fit_uv` / `contain_rect` (cover crops round a focus point).
- **Fonts** (`font.hpp`): stb_truetype, compiled only in `font.cpp` with the engine's libm in
  place of the platform's, so glyph coverage is the same bits on every row. Glyph masks are cached
  by glyph, size and quarter-pixel phase. `ui_font(Weight)` is the built-in Barlow Condensed (two
  weights, OFL, `engine/ui/fonts/OFL.txt`), pinned and hashed in `cmake/Ui.cmake` and compiled in.
- **The CPU raster** (`raster.hpp`): the draw list into an image. The labs' pictures, the tests'
  pixels, and the reference the GPU pass is held to.
- **The GPU pass** (`engine/render/ui_pass.hpp`, the `render` skill): the same draw list in
  one instanced pass after post, into a UNORM output. It shares the raster's rules (coverage at
  the pixel's centre, the clip rule, `place_glyphs`), so a change to how the raster decides a
  pixel changes `ui_pass.wgsl` in the same PR. `tests/render_ui_pass_test.cpp` and the
  `menu-gpu` lab (`make lab LAB=menu-gpu`) hold the two to 3 levels of each other.
- **Backdrops** (`background.hpp`): layers in UNIT coordinates of the area they fill (so one
  backdrop reads the same on every screen shape): colour, gradient, glow, scrim, vignette, dim, a
  drifting image (`Drift`: a slow zoom and pan, out and back, eased) and the live scene (the frame
  handed to `draw_background`). The console's panel is a `Background` drawn into its box.
- **Menus** (`menu.hpp`, `menu_view.hpp`): the model is pages of items (action, toggle, choice,
  slider, label, back), the page stack, the focus and the events out; it never calls the game.
  The view lays a page out by the screen's SHAPE (landscape: a column to one side; portrait: the
  width, anchored low), scales to a 720 px reference, shrinks a page that would not fit as far as
  its words read and past that scrolls it (a row out of sight has an EMPTY box in
  `MenuLayout::items`: a view of your own skips it; `more_above`/`more_below` hold the arrows), glides
  the highlight and fades a page in, stepped by the caller's dt so a recorded run draws the same.
  `layout_problems` names what a screenshot would show wrong.
  A row may be `advanced` and a disabled one may say `why`; a view of your own skips every row
  `Menu::shown` says no to. `menu_search.hpp` finds rows over all pages, `menu_size.hpp` is
  `menu_scale` and `menu_fill` (`docs/console.md` § What every menu shares).
- **The list page** (`list_page.hpp`, `docs/console.md` § The list page): a page of many rows in the
  letters a game lends (`PageLetters`), with columns the player arranges, a panel about the row
  picked and the look at one row over a picture. DEMOS and the server browser are drawn by it;
  `check` names what does not fit. `tests/ui_list_page_test.cpp`.
- **The play bar** (`play_bar.hpp`): a video player's seek bar over any timeline (a demo, a
  replay): markers in a highlight kind's colour, a tooltip, play and pause, the clock and speed;
  the pointer's drag (`play_bar_pointer`) is its only state. Scaled to a 720 px reference and
  lifted over a HUD by `bottom_px`. `tests/ui_play_bar_test.cpp` checks it to the pixel; the
  `se-highlights` lab pictures it over a game.

## The HUD kit (`engine/hud/`, `ge::hud`)

`docs/hud.md` is the design of what the kit becomes (M10d–M10h): the HUD as data, a layout the
game sets in its `hud.cfg` and the player tunes with `hud_` cvars or by dragging, skins, the
instruments and the minimap. Read it before adding an element or a widget.

- **Faces** (`face.hpp`): a HUD's type is a `Face`, a TrueType font of the 2D layer or a bitmap
  charset, behind one size (the line's pixel height) and one baseline. A charset run is one image
  box a character over the charset's atlas, built on first use at the multiple of 64 px whose
  cells are at least the run's height. `draw_shadowed` puts every HUD word over an outline and a
  drop in the shadow colour: that, not a plate, is what reads over white snow.
- **The frame** (`hud.hpp`): sizes in a `Style` are pixels at a 720 px short side; `frame_for`
  scales them (clamped, so a phone's words stay legible) and takes the platform's insets and the
  margin off the screen for the safe area. `place` anchors a box to one of nine points of it, and
  a `Stack` lays boxes down from a top anchor or up from a bottom one.
- **Widgets** are a struct, a `measure` and a `draw` into the box the measure was placed at:
  `Readout` (a value over its caption), `Big` (a number and its unit), `Meter` (0..1 or centred
  -1..1, ticks), `Pips` (charset symbols: stars, hearts), `Banner` (a prompt on a plate). The
  `Feed` (`feed.hpp`) holds, fades and slides lines in on the caller's clock.
- **The crosshair** (`crosshair.hpp`, `crosshair_styles.cpp`, `crosshair_code.hpp`): ten styles as
  shapes, shaped by `crosshair_gap`, `crosshair_thickness` and `crosshair_outline`, and a code to share
  one. Parts are laid twice, rims then light, and no pass may cover a pixel twice: at half opacity it
  shows. The `hud-kit` lab's `crosshairs` sheet pictures every style under each setting.
- **The check**: a view returns every box it drew as `Placed`; `layout_problems` names overlaps
  and boxes off the screen, and a HUD lab fails on any. Fix the layout or shorten the words.
- **A game's HUD** is a snapshot (a pure function of its state and what the HUD remembers across
  the run), its words, and a view over the kit. Fall Line's is `games/fall_line/hud/`: the
  snapshot is where a new figure is read, `words.hpp` where its words go, `view.cpp` where it is
  placed. Race and trick figures wait until races and tricks are a player's to run.

## The charsets (`engine/charset/`, `docs/charsets.md`)

- Ten monospaced ASCII fonts, each committed at 256, 512 and 1024 px as one channel of
  coverage on a 16 x 8 grid of 1:2 cells. A byte's cell is `cell_rect(size, code_of(byte))`,
  and the advance is the cell's width (half its height). `atlas_size_for(cell_h)` picks the
  atlas to shrink from. Codes 1..31 are UI symbols (`Sym`), 10 stays empty, and 127 is the
  missing glyph.
- The fonts are built, not drawn by hand. Seven share one set of skeletons
  (`design_glyphs.cpp`, a small path language) stroked by each font's `Style` (`charset.cpp`'s
  `style_of`). Terminal and matrix are pixel art (`pixel_art.cpp`), and segment is bars. To
  change a glyph, edit its skeleton or its art. Then rewrite the atlases with
  `GE_GOLDEN_WRITE=1 build/<preset>/tests/charset_charset_test`, and show `make lab
  LAB=charsets` before and after.
- No ink may touch a cell's outer pixel ring at 256 px; only the box lines and shades reach the
  edge, so that they tile. `fit` in `pen.cpp` narrows a glyph that is too wide.
- Effects are a `Look` (fill, erode, outline, shadow, glow, bevel, overlay) over the tileable
  layers. Sizes are shares of the cell height, so a look stays the same at any text size.
  `paint_text` is the CPU reference, and `make lab LAB=charset-looks` pictures it. A GPU text
  pass (M27b) must match it.
- Every new code, font or look must stay ASCII, monospaced, and our own drawing. Never trace or
  embed outside font data.

## Rules

- **Every word the player reads** comes from the game's strings table; a menu item's `text` and
  `hint` are filled from it. No literal text in a draw call in game code.
- **Input is the game's**: the menu takes edge-triggered presses (`MenuInput`) that M19's `menu`
  context produced; key repeat is the input layer's.
- **Check every layout at the reference viewports**: 1280x720, 390x844 and 844x390 (`make lab
  LAB=menu`). A layout problem fails the lab; fix the layout or shorten the words, never the check.
- A menu's look is a `MenuStyle` (fonts, sizes at the 720 px reference, colours); a game sets its
  own and changes no engine code for it.
- Fonts that ship are licensed for it (OFL or similar), pinned by commit and hash, and their
  licence installs with the package.

## Fall Line's UI (`games/fall_line/app/`)

- The shell's surfaces (`splash | menu | loading | pause | run | replay`) and the rule that only
  the pause card stops the simulation; the front door sits over the live mountain (M22c).
- Settings are cvars (M21); records and ghosts are saved through the platform's save directory.

## Dev UI

Dear ImGui, compiled only with `GE_DEV_UI=ON`, for the developer page (the instruments, the free
camera, the REPRO line). It is never on a release path.

## Labs

- `menu` (M22a): the front door over every backdrop kind, both pages at the three viewports, the
  highlight's glide, a page's fade and a picture's drift, every picture captioned. Its smoke
  digest is in `tests/digests/`: a change to the raster, a font or the layout moves it, so
  look at the pictures, then rewrite the row (`--write-digests`).
- `hud-kit` (M10a): a racer's and a shooter's HUD made from the kit alone, over daylit snow and a
  dim corridor, at the three viewports, and every charset as a HUD face. Pure CPU, digested.
- `hud` (M10a, `gpu_` so built with GE_GPU): Fall Line's HUD over the game's own frame on the
  software adapter, the free ride's moments (cruising, in the air, hunted, the most news) and a
  staged moment with every widget up, at the three viewports. Any layout problem fails it.
- `charsets` (every atlas, a specimen of each font in use) and `charset-looks` (the layers, every
  look, a mock game screen) are M27a's.
- M10c lands `screenshots`: every card at 1280x720, 390x844 and 844x390, each captioned with its
  state and what to look for (overlap, clipping, legibility).

## Rules learned

Promoted from the lessons (`skill-reflection`): each held once in a real change, now always true.

- A glyph's margin is measured after the style, so wide and slanted letters are fitted, never hand-nudged. (engine/charset/pen.cpp, tests/charset_charset_test.cpp)
- Banding seen in a lab picture may be the viewer's, not the raster's; read the PNG's pixels. (engine/ui/raster.cpp, engine/lab/labs/ui_menu_lab.cpp)
- Designated initializers warn on members without a default under -Wextra; give each one `{}`. (engine/ui/menu.hpp)
- A drop shadow alone does not carry white HUD words over white snow; outline them too. (engine/hud/face.cpp)
- A state change made between steps has its event wiped by the next step; read it at once. (games/fall_line/labs/gpu_hud_lab.cpp)
- A menu's root page shows the style's logo, not its own title. (engine/ui/menu_view.hpp, games/fall_line/app/menus.hpp)
- A box sized from a text's advance can be a hair narrower than the advance; fit with slack. (engine/ui/console.cpp)
- Floating-point from_chars does not build on Apple's standard library, so text numbers go through strtod. (engine/charset/design.cpp)
- Prove a HUD rewritten as data by its draw commands, not by the hud lab's digest. (games/fall_line/hud/view.cpp)
- A HUD child takes its parent's scale, so hang a picture from a picture. (engine/hud/layout.cpp)
- Alarm on the weather's wind, not the felt one, for anything that moves fast. (engine/hud/instruments.cpp)
- Before a menu row toggles a cvar, grep that the window reads it; a cvar that exists is not a feature that works. (games/shooters_edge/menu/main_menu.cpp, games/shooters_edge/classic/enhance_switches.hpp)
- A pixel font draws taller than the size asked; space rows by what it draws. (engine/ui/console.cpp)
- An image whose pixels change bumps its revision, or the GPU keeps the old texture. (engine/ui/image.hpp, engine/render/ui_pass.cpp, engine/capture/gallery_page.cpp)
- A new HUD look is its own rows in the table plus a fill, and the se-hud lab is its layout check. (games/shooters_edge/hud/layout.cpp, games/shooters_edge/labs/se_hud_lab.cpp)
- A file picker lists by name and checks by bytes; the client recording's plain extension is derived, never spelled. (engine/vfs/browse.hpp, games/shooters_edge/client/demos/demo_pack.cpp, games/shooters_edge/client/demos/demo_check.cpp)
- A menu view fades a page in; settle it before a still. (engine/ui/menu_view.cpp, games/shooters_edge/menu/game_menu.cpp)
- Dim a menu row by the cvar or command it needs, not by a list of what is built. (games/shooters_edge/menu/main_menu.cpp)
- The glyph sheet's second-set blank is a drawn glyph; skip it when reading text back. (games/shooters_edge/menu/scoreboard.cpp)
- A glyph mask is drawn at its keyed size, or a lab's pixels depend on the lab before it. (engine/ui/font.cpp)
- A draw list clips to its size, so one never begun draws nothing. (engine/ui/draw.hpp, engine/ui/debug_sheet.cpp, tests/ui_debug_sheet_test.cpp)
- A swapped picture joins its set at the set's density, never at its own. (games/shooters_edge/games/q1/menu/q1_menu_art.cpp, games/shooters_edge/games/q1/hud/q1_hud_art.cpp, games/shooters_edge/games/q1/client/qw_adapter.cpp)
- A game's main menu is its own table; a classic game's HUD has no free-art choice. (games/shooters_edge/menu/main_menu.hpp, games/shooters_edge/client/content/classic_pictures.hpp)
- A classic menu row with no words in the pack is cut from the strips' letters; a demo frame needs its fx run up. (games/shooters_edge/menu/classic_view.cpp, games/shooters_edge/labs/gpu_se_attract_lab.cpp)
- Quake II's menu plates are monospaced cells; build a missing word as a plate of whole-height cells. (games/shooters_edge/menu/classic_view.cpp, games/shooters_edge/games/q2/client/q2_adapter.cpp, games/shooters_edge/labs/gpu_se_attract_lab.cpp)
- Set a missing carved word from letter pictures cut at load, not from runs of the strips. (games/shooters_edge/games/q1/menu/q1_carved_letters.cpp, games/shooters_edge/menu/classic_view.cpp)
- Measure a classic strip's rows before aligning to them; its first band sits a pixel high. (games/shooters_edge/menu/classic_view.cpp, games/shooters_edge/games/q1/menu/q1_carved_letters.cpp, games/shooters_edge/menu/games_page.cpp)
- At the pack's own size a carved letter missing in one size is the other with its straightest lines doubled; larger, every letter is drawn from its outline (`draw_relief`). (games/shooters_edge/games/q1/menu/q1_carved_letters.cpp)
