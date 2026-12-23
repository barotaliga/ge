Status: done
Milestone: **Return to Castle Wolfenstein's match server checks a player's packs and sends the ones he lacks**: what M77du left
Exit: with `sv_pure 1` the original's client and ours, given the server's added pack or fetching it, play on our server, and one whose files differ is put out; with `sv_allowdownload 1` the added pack arrives whole, a pack of the game itself never goes; both servers name the same packs; held by `tests/rtcw_packs_test.cpp` and `se-rtcw-interop --keep=1` run on both
Labs: `se-rtcw-interop`

**Built (2026-12-23).**

- **The game's half of the kit's packs** (`rtcw/net/rtcw_packs.hpp`): which packs are the game's own
  and never sent (`pak0-8`, `mp_pak0-8`, `sp_pak0-8`, `mp_bin`), which reads count a pack as used, and
  the three programs. A match tells its packs as each level starts, so the map's own pack is asked of
  every player who lacks it.
- **The settings** start as the original's do: `sv_pure 1`, `sv_allowdownload 1`,
  `sv_download_maxrate 42000` (`sv_dl_maxrate` is its other spelling). A folder without `mp_bin.pk3`
  (the disc before its 1.41 update) holds no client programs, so nothing can be proved: the server says
  so once and lets everyone in.
- A level's settings name the mod's folder, so a client looks for its packs there.

**Checked beside the original's server**, both at `sv_pure 1` on one map from an added pack, the same
four clients on each: `sv_paks` and `sv_pakNames` are equal value for value.

| Client | The original's server | Ours |
| --- | --- | --- |
| Ours, without the pack | fetched, joined | fetched, joined |
| The original's, without the pack | fetched, joined | fetched, joined |
| Either, downloads off | refused in words | refused in words |
| Asks for `pak0`, `mp_pak6` | refused | refused |
| The original's, programs from elsewhere | put out | put out |
| The original's, one more pack of his own | plays | plays |
| Ours, one more pack of his own | put out | put out (M77fi) |

**Left**: two faults of the shared kit that this check found: `M77fi`. A map in `pak0` is still taken
by a match (`fs.mp_nosp_bsp`).
