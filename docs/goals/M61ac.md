Status: open
Milestone: **Final Doom**: TNT and Plutonia, two installs of Doom II's module listed by their own names
Exit: Both archives are found, all 64 levels play from start to exit from the player's own copy with their own names, stories and music, and their recordings play to their end; TNT's MAP31 can be finished, and is as shipped with `sv_mapfix 0`
Labs: none (M61t's lab over its recordings)
Priority: 25
Phase: 1.5

Asked for by the owner on 2027-01-02, in this port and not after it, and inside Doom II's module (the same day): it
has no weapon, monster or rule of its own, as a mission pack has not. Its items are the rows marked `M61ac` in
`porting/shooters-edge/doom-ledger-levels.md` (8 missing on 2027-01-02).

**The yellow key of TNT's MAP31 is mended (the owner, 2027-01-02: "Fix the bug", "but have the bugfix as a variable").** In the
common 1.9 release of `tnt.wad` the level's only yellow key (thing 470) is marked for games with several players, so a
player alone never gets it. The one exception to "bugs included".

- **The setting:** `sv_mapfix`, 1 by default: a game's maps with known faults are mended as they load; 0 plays them as shipped. No
  such setting is there for all games: Quake II's `sv_vispatch` mends the visibility of four maps and stays what it is. So
  the setting and the list of mended maps are the classic layer's, and a game's module hands in its rows.
- **The mend:** the mark is taken off that one thing. It is done only when the level's own list of things is the faulty one, told by
  checksum (MD5 `ffabf1697e30e333dcb0d5ac4b6645fb`), never by the map's name. The player's file is not touched.
- **Agreed in a match:** it is the server's, told to every player as it joins like the other rules, and it holds from the level's load.
- **Recordings:** ours hold the value they were made with. The original's always play the map as shipped. TNT's own
  three are on MAP01, MAP12 and MAP13, so none is on this map.

- **Written in:** games/shooters_edge/games/doom2, classic for `sv_mapfix`; the thread works under GPL-2.0-or-later, from the standards' published texts.
- **Starts after:** M61z.
- **Can run beside:** M61ad, M61v to M61y.
