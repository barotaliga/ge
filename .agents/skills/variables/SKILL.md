---
name: variables
description: "Use before adding, renaming or changing a setting (cvar) in Shooter's Edge or a classic game: whether it earns a setting at all (the settings round's keep and drop rules, the HUD layout file instead of per-element settings), which layer registers it (with the layering skill), its name (prefix, sub-settings, switches, one name one meaning, a game's spelling as a synonym), its kind for the look (classic, truthful or modern), classic mode (vid_classic) holding a modern one where it is registered (`classic_mode`), the quality table (r_quality's rows), and the tests that hold it. The engine's console mechanics are the console skill's."
---

# Variables: adding a setting that follows the patterns

A setting (a cvar) is the player's handle on one thing. Each one answers six questions before
its first line: **whether** it earns a setting at all, **where** it is registered, **what** it is called, **what kind** of picture
setting it is (if any), **whether classic mode holds it**, and **whether r_quality sets it**.
The console's mechanics (tiers, cfg files, binds, `Cvars::add`/`bind`, synonyms, layers, scopes)
are the `console` skill's and `docs/console.md`'s; this skill is the pattern our games follow on
top of them.

## 0. Whether: does it earn a setting?

The settings round (M119, `docs/goals/M119.md` § The rules) cut every game to the settings that
make it better or meaningfully configurable, and a port keeps to the same bar from its first file:

- **Keep**: the game's own classic settings and their meaning, every setting a menu row shows,
  the quality rows and the classic look, the server and match rules, the bots' settings, one
  general setting per HUD element group.
- **Not a setting**: a per-element place or size (the HUD's layout file and `hud_element`,
  `engine/hud/layout.hpp`, hold every element), a modern client's visual extra that classic
  enhance already covers, team-chat scripting words, network tuning, chat sound channels, overlay
  places, debug knobs, console cosmetics. Its behaviour is the default, written as a constant.
- **A spelling is a synonym**, never a second setting (§ 2); a classic-layer setting any game
  would want goes to the engine through the clean room (`lift`).
- **Hooked up or not added**: a setting lands with the code that reads it and a test or a menu row
  that shows it working; one that nothing reads fails review.

A port's ledger marks each of the original's settings as one of ours, a synonym, or not taken with
the reason (`docs/porting/settings.md`).

## 1. Where: the lowest layer whose games all mean the same by it

Load the `layering` skill first: a setting lives on the lowest rung where every game means the
same by it, and lifts there when a second game wants it. The console's layers, registered in this
order (`games/shooters_edge/client/window/cvar_layers.hpp`):

| Layer | What registers there | Example |
| --- | --- | --- |
| `engine` | any game would want it (`engine/`) | `vid_vsync`, `crosshair_alpha` |
| `shooter` | every shooter (`genres/shooter`) | the move's knobs |
| `classic` | the picture over classic maps, every classic game (`games/shooters_edge/classic/app/look_cvars*.cpp`) | `r_bloom_strength`, `vid_classic` |
| `shell` | Shooter's Edge itself (`games/shooters_edge/client`, `menu/`) | `r_quality`, `hud_style` |
| `game:<id>` | one game's own meaning (`games/shooters_edge/games/<id>/client/<id>_cvars*.cpp`) | a game's own tuning |

- **A value that is right for one game only** (its demos' folders) is flagged `kPerGame`: each game
  keeps its own and it is never in the config the games share (`docs/console.md` § Settings each
  game keeps for itself).
- **A shared name means each game's own thing.** A game that registers a name a lower layer has
  declares the overlap: `Overlap::same` (one setting, the game's default) or `Overlap::own` (the
  game's meaning; the lower one set aside while it is loaded). An undeclared meeting is a clash
  a test fails.
- **A lifted feature reaches no other game until the owner wants it there.** What one game brought
  to the engine, a plugin or the classic layer lands as shared code only: the other games neither
  include it nor register a setting for it. Ask the owner whether every game should have it, and
  say which games can use it. A game that takes it then calls the shared piece itself, and gives it
  a setting only when a player gains one (a shared function called from its `add_cvars`).
  Prove it: the pictures of the games left out are the ones before.
- **One value per game** where a player wants it so: `<scope>:<name>` (`Cvars::set_scoped`), never
  a second setting.

## 2. What: its name

`docs/console.md` § Names is the rule; in short:

- **The prefix is the category**: `r_` the picture (never `gl_`), `v_` the view's motion and
  tints, `cam_`, `demo_`, `tv_`, `scr_`, `vid_`, `m_`, `s_`, `hud_`, `cl_`, `sv_`. No module's
  prefix: classic enhance's switches are `r_decals`, `r_blood`, `s_upscale`, never `ce_...`.
- **A sub-setting is its parent's full name plus `_`**: `r_blood` → `r_blood_amount`.
- **A switch is positive**: named for what it turns on (`cl_predict`, not `cl_nopred`).
- **One thing is one setting.** Our short name is the main one. A game's own spelling of the same
  thing is a **synonym** in that game's layer only (`add_synonym`, `add_mapped_synonym`,
  `add_scaled_synonym`, `add_inverse_synonym`), shown or hidden by `con_synonyms`. It is never a
  second cvar.
- A game's own setting and every userinfo/serverinfo key the protocol or its mods read keep the
  game's name.

## Fair play: does it help more than the original game did?

Ask it of every new setting: can it show a player something the original would not have (behind a
wall, round a corner, an item come back, an enemy easier to see) or do something for them? Then it
goes on the shared list, `kOurs` in `games/shooters_edge/classic/rulesets.cpp`, locked at the
value the original had, in the same change. `competition` (in every game) and every league's
ruleset hold that list, so one line covers them all. What the original game has of its own is left
off; what only Quake lacks goes on `kOursInQuake`. A light, a shadow or a reflection counts: each
has told a player what was out of view.

## 3. What kind: classic, truthful or modern (picture settings)

Sort every picture setting into one of three kinds, and say which kind in the PR:

| Kind | Meaning | Classic mode |
| --- | --- | --- |
| **classic** | a look the original game could already draw: a later client's tweak (brightness, a tint, the held weapon's place, crosshair size, particle size) | free |
| **truthful** | the original's look drawn better than it could be: smoothed motion (`r_lerpmove`), the scale (`r_scale*`), anisotropy, upscaled packs, coloured light (`r_loadlit`) | free, unless its quality row holds it (the upscales and `r_loadlit` are rows) |
| **modern** | our own look: every classic-enhance switch, bloom, live shadows, ray tracing, ragdolls, every effect, and every strength or share of one | **held** |

When a setting is hard to sort, ask "could the original renderer have drawn exactly this?" (classic),
then "is it still the original's picture, only cleaner?" (truthful). Anything else is modern.

## 4. Classic mode: a modern setting is held where it is registered

`vid_classic` 1 (classic mode, `games/shooters_edge/classic/classic_mode.hpp`) draws the game
as it was first made: `Picture::classic` picks the classic drawing, and every modern setting is
HELD (a `Cvars::lock`, owner `vid_classic`). A player who changes one reads
`Classic mode (vid_classic 1) has disabled r_bloom. Type vid_classic 0 to turn classic mode off.`,
and gets their own value back when classic mode goes off. There is no other look switch: never
add one (`r_look` was removed for that reason).

A modern setting is held in ONE of two ways, both chosen where it is declared. Never write hold
code or a list of names of your own:

1. **A row of the quality table** (below): held at level 0's value. Every classic-enhance switch
   (`classic/enhance_switches.cpp`'s catalog) is one.
2. **`classic_mode(...)` round the registration**, for a modern setting that is not a row:

   ```cpp
   // held at its default: a strength or share, moot with its feature off
   ge::classic::classic_mode(bind(cv, {.name = "r_bloom_strength", ...}, &picture.bloom));
   // held at the value that turns it off: a modern feature that is on by default
   ge::classic::classic_mode(bind(cv, {.name = "r_raytrace", ...}, &picture.raytrace), "0");
   ```

   A setting registered below the classic layer (the engine's crosshair, the held weapon's
   breath in `view/hand.cpp`) is marked by name beside the switch's hold in
   `games/shooters_edge/menu/quality.cpp`'s `add_classic`: `ge::classic::classic_mode("name")`.
   One the engine registers for Shooter's Edge's own call (the view's `v_body`, `v_breath` in
   `client/view/present.cpp`'s `add_view_camera_cvars`) is marked by name in that call, so every console
   that registers it holds it, the menu or not (a lab's bare console: `hold_classic_mode(cvars,
   true)` is classic mode, never a field zeroed by hand).

The value held must draw the original: a feature off, or a share at the game's own (a share of 1
that means "as the game did" stays at 1, so a game's own drift or bob is kept).

## 5. Quality: r_quality's rows

`r_quality 0..10` (`games/shooters_edge/menu/quality.cpp`, `kRows`) writes every row at once.
Level 0 is the original, pixel for pixel: `vid_classic 1`, every row at its classic value. A
setting gets a row when it is a real cost or look step a player would want the slider to move
(a classic-enhance switch, a shadow or water stop, the scale). A row needs a value at every level,
and level 0's must be the original's. A strength knob gets no row: it is held by `classic_mode`
and keeps its default. `r_quality` with no classic enhance built in does not exist, and
`hold_level_zero` starts the picture at level 0.

## 6. The words and the tests

- `.help` says what it does in a player's words, in full sentences, for a player who has never
  seen the original (M119g rewrote every kept one to that bar); `.values` lists the values and marks
  `(the default)`; `.related` names its neighbours. No `next:`, no backticks (player text).
- `tests/shooters_edge_quality_test.cpp` holds the table (every row a cvar the window keeps,
  levels distinct) and classic mode's refusal; add a check there for a new hold that matters.
- A setting a lab sets uses its name in `--cvars`. Never set a lab's look by any name but
  `vid_classic`.
