Status: in progress
Milestone: **The older games' figures, maps and sounds in Return to Castle Wolfenstein**: `cr_player`, their maps with this game's items by role, their announcer and item sounds
Exit: a map of Quake's, of Quake II's and of Quake III Arena's played under its match rules, and a match with each game's figure drawn as every player
Labs: `se-remix`, `se-client --game=rtcw --remix-items=1`

The other way round from M77gi, and best after it: the item roles and the maps' words it writes serve both. The rules
need a side, a spawn and an objective from maps that have none, so a plain match without objectives comes
first.

`cr_player`'s rows are in (`kRemixFigures`, `profiles/remix_arsenal.hpp`): Quake's player, Quake II's male in the
grunt skin and Quake III Arena's sarge.

**The figures are in.** `cr_player` q1, q2 or q3 draws every player of a match, and the campaign's own soldier, as
Quake's, Quake II's or Quake III Arena's man: `rtcw/client/rtcw_worn_figure.*` picks and poses,
`gpu_rtcw_worn_things.*` reads them. The Axis are in red and the Allies in blue, and each is drawn as tall as the
body that can be hit. Seen on mp_beach: `labs se-rtcw-level --content=<packs>/rtcw --map=mp_beach --figures=q3
--remix=<packs>/q3 --bots=3 --views=2` (`--firing=2 --holds=3`, `--fallen=2`).

What they do not show: Quake's man has no crouch; neither he nor Quake II's shows which gun is held; a player's class
is not seen; Quake II's demo has no side's skins, so both sides look alike with it; the status bar's face is still
this game's.

**The window opens the older games' maps.** `load_remixed_map` (`client/remix_entities.cpp`) gives a map for this game
its brushes and the third family's bits, and leaves its entity text to this game's server, as it does for Quake III
Arena.

Left: this game's server playing those maps, and their announcer's and items' sounds.
