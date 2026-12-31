Status: done
Milestone: **The older games' figures, maps and sounds in Return to Castle Wolfenstein**: `cr_player`, their maps with this game's items by role, their announcer and item sounds
Exit: a map of Quake's, of Quake II's and of Quake III Arena's played under its match rules, and a match with each game's figure drawn as every player
Labs: `se-remix`, `se-client --game=rtcw --remix-items=1`

The other way round from M77gi, and best after it: the item roles and the maps' words it writes serve both. The rules
need a side, a spawn and an objective from maps that have none, so a plain match without objectives comes
first.

`cr_player`'s rows are in (`kRemixFigures`, `profiles/remix_arsenal.hpp`): Quake's player, Quake II's male in the
grunt skin and Quake III Arena's sarge.

**The figures are in.** `cr_player` q1, q2 or q3 draws every player of a match, and the campaign's own soldier, as
Quake's, Quake II's or Quake III Arena's man: `games/rtcw/client/rtcw_worn_figure.*` picks and poses,
`gpu_rtcw_worn_things.*` reads them. The Axis are in red and the Allies in blue, and each is drawn as tall as the
body that can be hit. Seen on mp_beach: `labs se-rtcw-level --content=<packs>/rtcw --map=mp_beach --figures=q3
--remix=<packs>/q3 --bots=3 --views=2` (`--firing=2 --holds=3`, `--fallen=2`).

What they do not show: Quake's man has no crouch; neither he nor Quake II's shows which gun is held; a player's class
is not seen; Quake II's demo has no side's skins, so both sides look alike with it; the status bar's face is still
this game's.

**The window opens the older games' maps.** `load_remixed_map` (`client/remix/remix_entities.cpp`) gives a map for this game
its brushes and the third family's bits, and leaves its entity text to this game's server, as it does for Quake III
Arena.

**A match is played on them.** With `cr_enabled 1` and a game's install set (`fs_basedir_q1`, `_q2`, `_q3`), the
match's server takes a map this game lacks out of that game's packs (`games/rtcw/net/rtcw_match_remix.*`; `cr_expansions`
for their mission packs) and plays an ordinary match on it, scored by kills, until the round's time is up:

- `games/rtcw/server/rtcw_foreign_map.*` writes the map's entities and script anew. The starts are parted into two halves
  that lie apart (a capture map keeps its own two sides); each serves both the first body and every wave. The older
  games' items become this game's by role (`games/rtcw/defs/rtcw_item_roles.hpp`); the lightning gun is the flamethrower.
- `games/rtcw/server/rtcw_foreign_parts.*` turns the doors, lifts, trains, buttons, jump pads, teleporters and what hurts
  into this game's own, each at the pace and with the defaults of the game it comes from.
- The bots go from item to item and now and then to where the enemy sets out (the deed `roam`), use jump pads, keep
  out of slime, and start again when they are caught in a hole made for a smaller body.
- Whoever joins is told `cr_enabled` in the server's info, so our window opens the same map.

Everything asks `RtcwRulesSettings::foreign` first: a map of this game's own plays as before, bit for bit.

Played by eight bots on twelve maps (Quake's e1m1, e1m2, e1m3 and e1m5, Quake II's demo1 to demo3, Quake III Arena's
q3dm1, q3dm6, q3dm17, q3ctf1 and q3tourney4): kills on both sides on each. Labs: `se-rtcw-match
--content=<packs>/rtcw --q3=<packs>/q3 --maps=q3dm6 --bot-maps=<folder>`, and pictures by `se-rtcw-level
--content=<packs>/rtcw --map=q3dm6 --map-of=q3 --remix=<packs>/q3 --bots=3`.

What such a map lacks: monsters, keys, powerups and secrets stay out; a teleporter makes no sound.

**Its sounds are heard as theirs.** `cr_sounds` q1, q2 or q3 gives this game's players and items the older game's
sounds (`games/rtcw/client/rtcw_heard_as.*`, asked through `ClientModule::heard_as`; the SOUNDS row offers all three), and
`cr_announcer q3` has Quake III Arena's announcer count a match down and warn at five minutes and at one
(`ClientModule::voice_standing`; who leads is said only in games without sides). A weapon keeps its own sounds, as it
is lent whole by `cr_items`.
