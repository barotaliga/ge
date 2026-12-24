Status: done
Milestone: **The older games' weapons seen and heard in Return to Castle Wolfenstein's window**: held, fired, in flight and on the status bar as their own game has them, from `cr_items`
Exit: with `cr_enabled 1; cr_items q1` (`q2`, `q3`) a match hosted from the window plays with that game's weapons in every hand, their sounds and their missiles; nothing changed with `cr_enabled 0`
Labs: `se-rtcw-level --wear=q3 --remix=<install>`, `se-rtcw-hud --wear=q3 --remix=<install>`

Done 2026-12-24. The window reads the server's `sv_wear` and dresses the worn arm (M77gj) by its name: one row a
weapon in `rtcw/client/rtcw_worn_looks.*` holds its model at the eye and in others' hands, its missile, icon, light and
sounds. The models are read by `gpu_rtcw_worn_things.*` out of the packs classic remix opened; a beam is laid and
a rail's streak fades in `rtcw_worn_lines.*`; the icon (a file, or a picture in Quake's wad) and the one count that
stands for clip and reserve are `rtcw_worn_pictures.*`. A worn missile is marked by its server
(`kRtcwWornMissile`), so it is drawn and heard as what it is, after its owner has changed weapons too.

- With the packs closed (`cr_enabled 0`) on a server that has them worn, this game's own guns and sounds
  stand in; with nothing worn nothing is read or drawn otherwise.
- The campaign's characters keep their own weapons, and so does a player at a mounted gun.
- Where this game's packs hold a file of the same name (some of Quake II's launcher sounds), its own is
  heard; its own bursts, smoke, marks and lightning picture stand in for the other game's.
- `cr_items` reaches a server hosted from the window through the rows of `profiles/remix_arsenal.hpp`
  (`kRemixArms`), which come with the row for the shared side; `sv_wear` set on a dedicated server needs none.
- Seen on the maps in the labs. In the window itself a campaign level was started and its status bar read;
  a hosted match, and the sounds in a running window, have not been listened to or played.

Tests: `rtcw_worn_looks_test`, `rtcw_worn_things_test`, and cases in the HUD's, the event sounds' and the
playback's.
