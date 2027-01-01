# The HUD: a layout the game sets and the player tunes

A HUD is the figures, bars, dials and the map drawn over the frame while a run is played. The
engine's HUD lives in `engine/hud` (`ge::hud`, `ge_hud`). It started (M10a) as a kit of
widgets that a game's view code places by hand. This page is the design for what it becomes:
**the HUD as data**. The game declares its elements and their default places in a table.
The player then moves, resizes, hides and re-skins any of them, with cvars, the console, a cfg
file, or by dragging them in an edit mode. The roadmap rows are M10d to M10h
(`docs/goals.md`). M10b draws all of it in the game's window.

Fall Line is the first user (a speedometer dial, a wind meter, the minimap, the wanted stars).
Shooter's Edge is the second, and it needs health, armour, ammunition, a mana-style resource,
a compass and a crosshair. The figures differ, but the machinery does not, so it all lives in
the engine and nothing in it names a game.

## The model

### Elements

An **element** is one thing on the HUD: the speedometer, the minimap, the health bar. A game
declares its elements once, at start-up, as a table (`ge::hud::Layout::add`, an `ElementSpec`
each; built in M10d, `engine/hud/layout.hpp`):

| Field | What it is |
| --- | --- |
| `id` | A short lower-case name, used in its cvars: `speed`, `map`, `health`. |
| `kind` | The widget that draws it: `readout`, `big`, `bar`, `pips`, `banner`, `feed`, the picture kinds `picture`, `digits`, `strip` and `ring` (below), and the instruments `dial`, `wind`, `compass` (M10f); `minimap` as M10g lands. |
| `anchor`, `x`, `y`, `scale`, `alpha`, `show` | Its default place: one of the nine points of the safe area, an offset as a share of the safe area, a size and an opacity. |
| A kind's shape | A bar's length and ticks, the pips' symbol and size, the feed's column. |
| `under_corners`, `under` | The two clearance rules (below). |
| `parent`, `attach` | The element it hangs from, and which of its own nine points meets the parent's `anchor` point (below). |
| `unit`, `snap`, `fit` | A picture kind's size: screen px per art pixel at scale 1, floored to a whole number, and kept to a share of the safe area's width (below). |

Elements that share an anchor **stack** in table order, as the kit's `Stack` stacks boxes:
hiding one closes its gap, and an element's own offset moves it alone. Two rules keep the
centre clear. An element with `under_corners` on the top or bottom row's middle anchor drops past
its row's corner stacks when it would meet a box of either, so a narrow screen's air clock goes
under the corners' columns. An element `under` another stays at least a gap below that one's box
while it shows, so a prompt never sits on the air clock.

The kit's widgets (M10a) stay the drawing code. An element is a widget, a place and a shape.
Which elements show in which of the game's modes (on foot, on a machine, dead) is the game's
call, made every frame through the content below.

### Content: the game's values, written once a frame

The game writes each element's **content** every frame, by the index `add` returned: whether it
shows now, its words (value, caption, unit), its level (a bar's 0..1, or -1..1 centred), its pips
(count, lit, blinking off), its colour, and for a feed the feed and the clock. Nothing is looked
up by name in a frame. The HUD never reads the game's state. That split (a pure snapshot in,
pixels out) is what lets a lab, a test or a replay draw the HUD with no game running. Fall Line's
`fill_hud` writes its content from the M10a `HudSnapshot`. The instruments (M10f) read
numbers of their own from the content: a dial's `number` (its `value` is the figure in the face),
the `heading` a wind meter and a compass turn by, the felt and the weather's winds, and a compass's
`marks`. The minimap (M10g) will add a pose.

### The layout is one command

Every element's place is eight properties, set by one command, `hud_element <id> <property>
<value>` (registered by `add_hud_console`, `engine/hud/layout_console.cpp`). A set writes the
element's place directly, so the draw reads its own struct and never asks the console.

| Property | Meaning |
| --- | --- |
| `show` | 0 hides it. |
| `anchor` | `top_left` … `bottom_right`: which of the nine points it hangs from. A word that is none of the nine is refused. |
| `x`, `y` | Its offset from that point, as a share of the safe area's width and height (-1..1, y down), so a layout survives a change of resolution or aspect. |
| `scale` | Its size, times the HUD's (0.25..4). |
| `alpha` | Its opacity (0..1): every command it drew, faded. |
| `parent`, `attach` | The element it hangs from (empty: it stands alone; one declared before it) and which of its points meets the parent's. On a parent, `x` and `y` are in the parent's drawn units, not shares of the safe area (±4096). |

| Command or cvar | Meaning |
| --- | --- |
| `hud_element` | Alone: lists the elements. `hud_element <id>`: prints its place, each property beside the game's where they differ. `hud_element <id> <property>`: prints one. |
| `hud_reset [<id> [<property>]]` | One property, one element, or the whole HUD back to the game's place. |
| `hud_save <name>`, `hud_load <name>` | THE HUD LAYOUT FILE: the player's layout alone in `huds/<name>.cfg` (a `hud_reset` line, then the `hud_element` lines), to keep several or to share one. `hud_load` runs it; `exec huds/<name>.cfg` does the same. |
| `hud_scale`, `hud_alpha`, `hud_margin` | The whole HUD: its scale over the frame's, its opacity, and the margin (reference px) from the screen's safe edge. |
| `hud_<id>_…` | A game's own settings beside its elements: Fall Line's `hud_speedo_style` (`dial`/`number`) and `hud_speedo_max` (km/h at the dial's end, M10f). |
| `hud_edit` | 1 opens the edit mode (M10h). |

**Who sets what.** The game's defaults are its element table, so `hud_reset` returns to them. A
game that wants a different layout for a mode (or a shipped variant) calls `Layout::set_place`
from its code, which never reaches the player's config. What the player sets with `hud_element`,
typed or from a cfg, is THE PLAYER'S LAYOUT: `cfg_save` writes it into the config as
`hud_element` lines after the settings (a save part, `Console::add_save_part`; a game saving
one config in parts picks it with `SaveScope::parts`), so a later `exec` restores exactly what
the player set and nothing the game did. `hud_reset` takes a place out of the player's layout.

**One config for a series.** A line for an element no HUD on the console has (another game's
compass, read from the series' shared config) is kept as written: it is saved back, and applied
when a HUD that has the element is registered. A typed one says it was kept; a file's line is
quiet. Several layouts may share one console (a game's HUD and a second panel): `hud_element`
reaches every element of that id.

No HUD place is a server setting. A competitive server may one day want to forbid one (a minimap
in a mode that should not have it). That would be a later row, using the console's server tier,
and it is not planned here.

### Pictures and parents

A HUD drawn from pictures (a classic status bar, its digits, a row of weapon icons) needs four
more kinds and one more relation (`engine/hud/pictures.hpp`, `engine/hud/layout.hpp`):

| Kind | What it draws |
| --- | --- |
| `picture` | One image, its size in ART pixels: the image's pixels over its `density` (pixels per art pixel), so a set painted at 4x and a set at 1x lay out the same. |
| `digits` | A right-aligned field of `cells` figures from a digit sheet (0-9 and a minus), and from the sheet's alternate glyphs when `alt` is set (a low value's alarm figures). |
| `strip` | A row or column of cells: a picture each, shown or keeping its place, lit or framed, with a plate under it and a count over it; a cell's width from its picture when the strip gives none (the wide beam gun). |
| `ring` | An arc round a point, filled to a level; past 1 the second lap is drawn over it in its own colour. |

The picture kinds are sized by a **unit**: screen px per art pixel, the element's `unit` times
its scale. `snap` floors the unit to a whole number, so pixel art is drawn at 2x, 3x or 4x and
never at 2.7x, and `fit` caps the element at a share of the safe area's width (a 320-pixel bar
on an upright phone). When the unit is a whole number of the image's pixels the box samples the
NEAREST pixel (`ui::Box::nearest`, on the CPU raster and the GPU pass alike), so the art stays
crisp.

An element with a **parent** hangs from it rather than from the safe area: its anchor names a
point on the parent's drawn box, its `attach` the point of its own box that meets it, and its
offset is in the parent's units (a picture parent's art pixels), so a status bar's pieces are
declared at the bar's own coordinates and follow the bar wherever the player puts it. A child
takes its parent's scale times its own. A parent must be declared before its children; a hidden
parent hands its children on to its own parent (a loadout hung over an ammunition strip that is
off hangs where the strip would), and with no ancestor shown the child stands alone. A face drawn from a 16x16 character
sheet (`Face::glyph_sheet`) draws the counts in a set's own type.

A **strip** breaks into lines where a cell says `breaks` (its lines stacked across its run, each
aligned by `align`), and a cell may carry its own size (`w`, `h`) and its text's place (`text_at`),
so one strip holds a count beside its icon beside two guns on each line. A **mirrored** layout
(`Layout::mirror`) swaps left and right: every element takes the other column's anchor and attach
point and the other way along x, a strip's lines run from the right and its counts move to the
picture's other side, a ring is reflected; an element marked `fixed_side` keeps its place (a
centred status bar), and one marked `flush` sits on the screen's own edge past the margin and the
insets, so no row of the world shows under it.

Shooter's Edge's six HUDs (`games/shooters_edge/hud/layout.hpp`) are the first user: the
classic bar, the modern corners, the compact arch at the bottom centre, and three layouts after
today's shooters (`arena`: big figures at the bottom centre and the guns down the right edge;
`tactical`: a shield bar over the health bar and the loadout bottom right; `minimal`: small figures
only), one table picked by `hud_style`. The shell opens in the modern corners; a classic game's
layer sets `classic` as its own default while it is loaded (`add_game_look`), so Quake opens on
its status bar and Quake II and Quake III Arena on their own HUDs. Its options are cvars over every look: `hud_sbar 0` the
classic pieces without their panels, `hud_vitals right` the mirrored layout (health and armour on the right), `hud_guns ammo|pairs|row`
the guns two to a line by their ammunition (2-2-2-1, the beam gun alone since its picture is two
wide), each line led by its count or the counts apart, `hud_guns_all` and `hud_ammo_all` every slot
or only what is held; while the classic bars show, `status_lift` raises the weapon in hand over
them. Quake's own `cl_sbar_fill` tiles the strips beside a centred status bar with the game's
backtile picture (0 never, 1 in the classic picture at quality 0, the default, 2 always); Quake II and
Quake III Arena leave it off. In the classic look a centre print (a trigger's words) is drawn in the
console's own letters and size, centred, crisp and without a band, as the notify lines are. Each look is drawn from the game's free art or the classic set's own pictures: the window reads
those straight from the player's packs at start (or a lab from classic-enhance's cache). There is
no choice between the two: with a classic game loaded its own pictures are drawn, and the free art
only with Shooter's Edge's own content (`client/content/classic_pictures.hpp`'s `hud_art_of`).

Two more elements are any shooter's (`genres/shooter`), off until the player turns them on so no
look's stock picture changes. **The frag feed** (`hud_fragfeed_show`, top left;
`shooter/frag_feed.hpp`) is the last deaths as short lines, the killer's name, the weapon and the
victim's, each name in the colour of its side to the viewer; a game gives it its death lines as
templates (`shooter/obituaries.hpp`), which read a printed line back into who killed whom with
what, so it works on any server and in any recording, and a death it shows is not also said in the
notify lines. **The team overlay** (`hud_team_show`, bottom right; `shooter/team_overlay.hpp`) is
a table of the viewer's team, a row a player: name, place by the map's place names, health and
armour (the armour in its class's colour), the best weapons as one word and the rounds for the
best. The server tells each player of the team twice a second in a stuffed comment line a client
that does not know it skips, when the server allows it (`sv_teaminfo 1`, off by default); a
spectator, TV and a recording are told of every player always, and under a competition ruleset
the table is hidden while the player plays a match. Both are strips, so the
layout's cvars place and scale them (`hud_fragfeed_anchor`, `hud_team_x`, ...); `hud_sbar`
between 0 and 1 draws the classic bar's panels see-through over a full-height view. **A watcher's two lines** (`hud_watching_show`,
`hud_teamscores_show`, both on): whose eyes the view rides with their frags, and the teams' frags
(or the leader's), centred over the status bar while a recording or TV plays or a server is
joined to watch; a video export draws them there too and leaves them out of its corner's words.
**Short names** (`games/shooters_edge/classic/short_names.hpp`): the feed, the table and the
watching line show a name without its clan's tag when asked. `hud_names_short 1` cuts the front two
or more of a team's players share, back to its last mark (`[sa]razor` and `[sa]bps` read `razor` and `bps`;
`razor` and `raven` keep their names); `hud_names_prefixes` is the player's own list of tags, cut
from any name. Both are off until set, and neither leaves a name empty.

### The crosshair

`hud/crosshair.hpp` is any game's crosshair as the player sets it: `crosshair` (0 none, 1 the
game's own mark), `r_crosshair` (its style: 0 or empty the game's own look, 1..10 the ten below),
`crosshair_color` (empty the mark's own colours, one number a colour of the game's palette, or
"R G B"), `crosshair_size` and `crosshair_alpha`. A game registers the cvars over
its `CrosshairSettings` (`add_crosshair_cvars`), and the values the settings hold at that call are
the cvars' defaults, so each game keeps its own. `crosshair_picture` turns the settings, the game's
own mark and its palette into a `Picture` any screen draws: Shooter's Edge's HUD element
(`hud/crosshair.hpp` in the game) and Quake II's status screen (`games/q2/client/q2_bar.hpp`) both go
through it. `crosshair_x` and `crosshair_y` move it from the middle, right and down, in the HUD's art
pixels (a picture element's `Content::shift_x` and `shift_y`, which any element may take); a game
may shade it by its own shares of red, green and blue or colour it by the player's health
(`crosshair_health`: Quake II's `ch_red`, `ch_green`, `ch_blue` and `ch_health`).
`crosshair_image <name>` draws a picture of the player's own in place of every mark, at its own
pixels (one art pixel each) times `crosshair_size`, tinted and faded alike, even under `crosshair 0`.
The game reads it by name (`CrosshairSettings::read_image`; Shooter's Edge's
`client/content/picture_files.hpp`: `crosshairs/<name>` as a TGA, PNG, JPEG or PCX), once each time the
name changes; a name that does not read leaves the mark, with one line on the console.

**The ten styles** (`hud/crosshair_styles.cpp`) are the same in every game: a dot, an open cross, a
cross and a dot, a T open above, a ring, a broken ring, side arcs, a chevron, needles and a horizon
line. They are drawn as shapes at the screen's own pixels, sized for a 1080-line screen and grown with
it: a straight stroke is always an even number of whole pixels round the middle, so it is as sharp at
2160 lines as at 720, and a thin half-black rim keeps the white readable on a bright wall. A game draws
one so: once it knows a crosshair shows at all (its own setting is not "none"), it asks
`draws_crosshair_style`, and then calls `draw_crosshair_style` with `crosshair_tint`'s colour at the
place its own mark would stand, instead of drawing `crosshair_picture`'s. The player's
`crosshair_image` wins over a style. `crosshair_style_name` names them for a menu's row.

**Their shape is the player's**, in every game whose cvars `add_crosshair_cvars` registers, with
nothing for the game to do (`draw_crosshair_style` reads the settings). A game's own picture stays as
it is.

| Setting | What it does |
| --- | --- |
| `crosshair_gap` | -20 to 40 pixels of a 1080-line screen, at size 1: strokes, needles and the horizon stand further out or close in, a ring and arcs grow or shrink, a dot opens into a ring, a chevron drops. Closed up, a cross has no hole and a ring stays round its dot; below 0 the dot and the chevron are as they were |
| `crosshair_thickness` | 0.25 to 5 times the style's own. Under 1 a stroke may be one pixel wide, and then stands on the pixel right and below of the middle |
| `crosshair_outline` | 0 to 5 times the dark rim's own; 0 takes it off |

**A code to share** (`hud/crosshair_code.hpp`): `CH-2903Z-T08F8-271J6-8353G` carries the style, the
colour as red, green and blue, the size, the opacity, the gap, the thickness and the outline, so it
gives the same crosshair in every game. It does not carry where the crosshair stands, and the game's
own mark or a player's picture has no code. `crosshair_code(look)` and `read_crosshair_code(text)` are
the two ways; `crosshair_look` takes the look off the settings and `wear_crosshair` puts one on through
the cvars. Reading passes over case, spaces and dashes; a letter wrong or missing, other text and a
newer version are each refused in a sentence for the player, and change nothing. A game registers the
console's `crosshair_code [<code>]` with `add_crosshair_code_command`, handing it its palette and the
clipboard, and, when it has colours of its own over the player's (by health, shares of red, green and
blue), sets `CrosshairSettings::plain_colour` to turn them off when a code is put on. Every code
written must read for good: a change to its fields is a new version beside the old one.

Shooter's Edge draws them in its HUD element, on Quake II's screen and in place of Quake III Arena's
and Wolfenstein's pictures, `cr_crosshair`'s lent pictures included. Wolfenstein keeps its sign for a
friend in sight and the knife's dot, and draws no style where it draws no mark (a scope, binoculars,
a gun on its stand, leaning). Each menu has a row for the setting, which draws the
style beside the page while it has the focus (`menu/crosshair_preview.hpp`). The modern menu's
Crosshair page (`menu/crosshair_page.hpp`) keeps the preview up for every row, adds Gap, Thickness,
Outline, Copy Code and Paste Code, and dims what shapes a drawn style while the crosshair is the
game's own mark or a picture. Classic mode holds it at 0. A mod's own HUD code draws its own crosshair, which this does not reach.

### The corner readouts

`hud/frame_graph.hpp` draws the frame rate (`scr_showfps`) in the top-right corner, and
`hud/corner_readouts.hpp` stacks any game's readouts under it: `scr_showspeed` (1 the speed over the
ground, 2 the whole speed) and `scr_clock` (1 the time of day, 2 the game's time). The game fills a
`Readings` each frame (its player's speed in its units a second, the clock); `add_readout_cvars`
takes the `ReadoutSettings` it is handed as the defaults, as the crosshair's do.

Under them, in a game joined on a server, `hud/net_graph.hpp` draws the **net graph**
(`scr_netgraph 1`, registered with the readouts): one bar for each of the last 64 packets from the
server, newest on the right. A bar's height is the round trip the client had measured when the
packet came, with 300 ms at the top. A red bar to the top marks a packet that never came, a yellow
one a packet that named a frame the client no longer held, and a short grey one a packet that came
before any round trip was measured (while signing on). Above the bars are the ping (the mean
measured round trip) and the loss (the share that never came) over the same packets. A game's
client records each packet into a `NetHistory` as it reads it (`net_arrived`, `net_lost`); the
`se-net` lab draws one for each condition preset (`net-graph`).

**The poor connection's sign** (`scr_netgraph 2`, `hud/net_sign.hpp`; If Poor in the menus) shows
nothing on a good link, and while the link is poor a small plate in the same corner: four bars and
what is wrong. It is judged by the clock over the last ten seconds (the delay over the last three),
and starts three seconds after the first packet.

| It says | When (over the limit) |
| --- | --- |
| PACKET LOSS 8% | 5% of the packets never came, and at least 8 of them |
| HIGH DELAY 240 MS | the mean round trip passes 200 ms |
| UNEVEN DELAY 45 MS | the round trips stand more than 25 ms from their mean, with what a slow server's frames add |
| LINK FULL 25% | the server held back 10% of its packets to keep within the player's rate |
| NO ANSWER 3 S | nothing has come for 1.5 s |

Yellow is past the limit, red twice past it. It goes once the trouble it names has been under 70% of
its limit, and every other under its own, for two seconds. The `net-link` lab measures the limits
on the simulated network: never up on a cable or broadband, under 5% of the time on wireless at home,
always up on a bad link. A game keeps a `NetWatch` beside its `NetHistory`, calls `watch_net` once
a frame while it plays on a server, clears both when it leaves or changes level, and calls
`draw_net_sign` where it calls `draw_net_graph`. It records the packets the server says it held
back with `net_choked`, apart from the lost ones.

Along the bottom of the screen, `hud/bottom_graph.hpp` draws a **development graph**: one column a
sample in its own colour across the whole width, newest at the right, a column `value x scale +
shift` units of the game's 2D screen tall, held to the graph's height. A game feeds it and owns
its settings: Quake II's `scr_timegraph` feeds each frame's time (a unit a millisecond), `scr_debuggraph`
draws it whatever feeds it, and `scr_debuggraph_height`, `scr_debuggraph_scale` and `scr_debuggraph_shift` size it.

## Skins: the player's and the game's own textures

A **skin** is a directory of images, `skins/<name>/`, that replaces an element's drawn parts.
Each part is optional, and a missing part falls back to the built-in look:

| Part | Used by | How it is drawn |
| --- | --- | --- |
| `frame.png` | every kind | **Nine-slice.** The corners are kept at their size, the edges stretch one way and the middle both ways, so one small picture frames a box of any size. The border width is in `skin.cfg`. |
| `fill.png`, `empty.png` | `bar` | The full and empty parts of the bar, cut at the value. They are cut, not stretched, so a pattern keeps its grain. |
| `icon.png` | `readout`, `big`, `bar` | A picture beside the figure: a shell, a heart, a mana flask. |
| `pip_on.png`, `pip_off.png` | `pips` | The symbol, lit and unlit, replacing the charset's star or heart. |
| `face.png`, `needle.png` | `dial`, `wind`, `compass` | The instrument's face, and its needle turned about a pivot that `skin.cfg` names. |
| `plate.png`, `marks.png` | `minimap` | The minimap's rim, and a sheet of map symbols. |

`skin.cfg` holds the numbers a picture cannot carry: the nine-slice border, the needle's pivot,
the value's colour and face. Images are PNGs in the game's data directory, loaded once, and
drawn by the 2D layer as image boxes, tinted by the element's colour; a frame is one box in the
layer's nine-slice mode (M22e). The PNG decoder moves
from `engine/lab` into the runtime for this. Later, a skin part may also be a procedural
texture recipe (M31), baked once and cached like any other texture.

## The instruments

These are kinds that are **drawn** rather than printed (`engine/hud/instruments.hpp`, built in
M10f but the minimap). Each reads the numbers in its content and draws itself. None of them reads a
game.

- **`dial`: a speedometer, a tachometer or any needle gauge.** It has a range, an optional
  **knee** that squeezes the low end into the first part of the sweep, so the band the player
  spends the run in gets most of the dial, and an optional **red band**. It has ticks and
  figures on a ring, a needle, and the figure in digits in the gap the sweep leaves at the bottom
  (the sweep runs 126 degrees either side of the top). The needle is eased toward its value in
  the view by a critically damped spring solved in closed form over each frame, settling in about
  0.1 s, so a bumpy reading does not make it jitter, it never overshoots, and the same clock draws
  the same needle however the frames cut it; a clock that went back or a gap over half a second
  jumps it. This is drawing only, and it never touches the simulation. Fall Line's speedometer
  runs to 140 km/h with its knee at 30 and red from 110.
- **`wind`: which way the air moves, turned heading-up.** The top of the dial is the way the
  player faces. The bold arrow through the middle is the wind he **feels**: the air where he
  is, less his own velocity, so at speed in still air it points straight back at him. A small
  mark on the rim stands on the side the **weather's** wind blows from and points inward, so the
  two never cross. The figure under it is the felt wind. When the weather's wind is past a gale
  the arrow and the figure turn the alarm colour (the felt wind's speed is used only when a game
  gives no weather, since a skier's own speed always makes a gale of the felt air), and under a
  calm floor no arrow is drawn. Fall Line asks for the air at his body's middle, 1.2 m over the
  snow, from the mountain's wind field, less his velocity.
- **`compass`: a strip of headings across the top.** The current heading is centred under a
  notch, ticks hang from the top and the cardinal points are lettered under them. A game can add
  its own marks (an objective, a teammate); a mark off the strip waits at its edge. Fall Line's
  is hidden until the player shows it (`hud_element compass show 1`).
- **`minimap`**: below.

Drawing these needs four primitives the 2D layer lacks today: **lines** of a width (with round
ends), **filled convex polygons** (a needle, an arrowhead, the minimap's chevron), **arcs**
(the dial's band, a ring's segment) and **rotated image quads** (a skinned needle, the map's
ground turned heading-up). Each is added to the CPU raster and the GPU pass together, with the
CPU as the reference the GPU must match within a stated error. They land in the 2D layer as
M22e: `line` and `polyline` (round caps), `arc` (a ring sector, an optional round end),
`polygon` (convex, up to 16 points), and a `rotation` about a `pivot` on any box, which turns a
skinned needle about its base and the minimap's ground about the player.

## The minimap

The minimap is the map around the player, **heading-up**. The plate turns about him so that
what is ahead is up, and a bend he sees going left on the snow goes left on the plate. It has
two halves.

- **The engine's (`ge::hud`, kind `minimap`)**: a plate (round or square, with its rim and a
  north mark that rides the rim) over a **ground image**. A **pose** places the image: the
  centre in world metres, the heading, and the span (metres across the plate). **Marks** are
  drawn over it: points, polylines and icons, each with a kind, a colour and an optional
  heading. It also holds the zoom rule. The span opens with speed, from a few hundred metres at
  a crawl to more flat out, because what the plate owes the player is warning time, not
  distance. The span follows the speed with a lag of about half a second, so a bump in the
  reading does not pump the zoom. Aloft, it opens with height above the ground. The minimap
  never paints the ground itself. It turns one picture.
- **The mountain's (`games/fall_line/kits/mountain`)**: the ground image, **baked once a map** off the
  frame's thread. It reuses the map picture's drawing (`games/fall_line/kits/mountain/picture`): the snow
  shaded by height and lit from the upper left, the contours, rock where the face is too steep
  for snow, the groomed runs, the woods with every tree, the village's streets and its
  buildings. It is baked at about a pixel every metre and a half, and capped at a size a
  phone decodes. The plugin also supplies the marks a ski area has: the runs coloured by grade,
  the lifts' lines, the helipad.
- **Fall Line's**: its marks, filled every frame. These are the player's chevron, the other
  skiers as dots, and, while he is hunted, the hunters and the area being searched.

The signs follow the engine's conventions (heading 0 is +z, clockwise from above). The turn
from world to plate is stated once in the minimap's pose and tested both ways: a mark ahead
draws above the centre, and a mark to the right draws to the right.

## The edit mode

`hud_edit 1` pauses the run, dims the frame and draws every visible element's box over it, each
labelled with its id:

- **Select** an element by pointing at it, or by stepping through them on a pad.
- **Move** it by dragging. On release, it re-anchors to the nearest of the nine points, so a
  bottom-right element stays bottom-right on a wider screen. It snaps to the safe area's
  edges, the centre lines and the edges of other elements.
- **Resize** it by dragging a corner handle (or pinching on touch, or the shoulder buttons on
  a pad). This writes its scale.
- **Hide** it, **reset** it, or step through its **skins** from an inspector that shows its
  place as it changes.
- **Live check**: the layout check (`layout_problems`) runs as the player drags. An overlap or
  an element off the screen is outlined in red but not refused. The player owns his own
  layout.
- **Leave**: Escape (or the pad's back button) keeps the changes, and `hud_edit 0` from the
  console does the same.

Every change is an ordinary `hud_element` line, so the console sees it, `cfg_save` keeps it, and
the same edit made by typing `hud_element map x 0.1` gives the same pixels. The edit mode is engine code
over the input layer's pointer, touch and pad events. A game only supplies a stand-in snapshot,
so that every element is visible while it is being edited.

## The scoreboard model

A match's board is drawn by each game in its own look, but what it lists is the same for every
game with players and scores, so the model is the engine's (`engine/hud/scoreboard.hpp`,
`ge::hud::Scoreboard`, M106h3). The game fills one `ScoreRow` per player in its server's slot
order (name, score, ping, loss, minutes, team, spectator, local) and asks the model:

- **`order_rows`**: the rows' positions as the board lists them. Highest score first, equal
  scores in slot order. A spectator ranks as -999 (`kSpectatorRank`): after everyone above it,
  beside a player who scored exactly -999, before anyone below.
- **`sum_teams`**: one `TeamSummary` per team (its key, score total, player count, lowest, mean
  and highest ping, the local mark). A row counts when it is not a spectator and has a name and a
  team. A team is known by the first 16 bytes of its team text, compared exactly. The mean is
  whole-number division; low and mean start at 999, high at 0. Teams are listed where their first
  counted row is, then a pass puts each place in turn against every later team and trades on a
  strictly higher total. That is not a stable sort: a trade can carry an equal team past another,
  and boards depend on exactly that order.
- **`local_team`**: the key of the local row's team, none when that row spectates or there is no
  local row. Every team with that key is marked, whether or not the local row counted.

The board keeps one fact across frames: `compact()`, set by `overflowed()` when the game finds the
rows ran past their space, and never cleared. What a score is called, which columns a genre shows,
the players' colours and every drawing of the board stay with the genre and the game.

## How it is held

- **Layout tests.** For each layout (the game's table, and cfgs that move, hide and scale
  elements), the test checks that only the named element moved and that the layout check
  passes at 1280x720, 390x844 and 844x390 (`tests/hud_layout_test.cpp`,
  `tests/fall_line_hud_test.cpp`).
- **The cvar round trip.** Edit, `cfg_save`, a fresh start, `exec`: the same boxes come back.
- **`hud-layout`**: Fall Line's HUD with every widget up in the game's places, after a player's
  cfg, and after `hud_reset`, at the three viewports. A problem in the game's layout, or a box the
  reset did not put back, fails it.
- **Skins.** A skin with every part draws from its pictures. A skin missing a part falls back
  to the built-in look for that part alone.
- **Instruments.** A dial at known values puts its needle at known angles. The wind arrow
  points back at a still-air skier. The minimap draws a mark ahead above the centre.
- **Labs.** `hud-layout`, `hud-skins`, `hud-instruments`, `minimap` and `hud-edit`. Each draws
  its pictures at the three viewports and digests them, and any layout problem in a game's
  default layout fails it.
