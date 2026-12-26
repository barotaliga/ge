# nQuake's configs

The settings, binds and aliases of nQuake, the QuakeWorld bundle, as `cfg_nquake 1` lays them
under the player's own (`../nquake.hpp`). They are compiled into the window and read as a pack of
their own: while they run, `exec` finds these files and nothing else, so their
`exec configs/config.cfg` never reaches the player's file of that name.

| File here | Its name in the pack | What it is |
| --- | --- | --- |
| `autoexec.cfg` | `autoexec.cfg` | nQuake's start: execs `configs/config.cfg`, and on the first start the defaults and `configs/preset.cfg`; then its help aliases and the startup message |
| `settings.cfg` | `nquake_default.cfg` | every nQuake setting: the HUD, the picture, the sound, the binds (after an `unbindall`), the team messages |
| `configs/config.cfg` | `configs/config.cfg` | the config a fresh install starts with: it only marks the first start (`_nquake_first_startup 1`) |
| `configs/preset.cfg` | `configs/preset.cfg` | what nQuake's installer writes from the player's choices, here with its default choices and no name |

The defaults file is kept here as `settings.cfg` because the build files may not name a classic
game (`tools/agents-index.mjs`, `BRANDING`); the pack gives it back its own name, which
`autoexec.cfg` execs.

The first three are nQuake's own files as its distribution ships them (the `nQuake/distfiles`
repository at commit `dfb2ac9299f72cbe399bf637dc3f7adc24295edb`: `non-gpl/qw/autoexec.cfg`,
`non-gpl/qw/nquake_default.cfg` and `gpl/ezquake/configs/config.cfg`), byte for byte (CRLF line
ends, the game's high characters; `.gitattributes` keeps them so), but for these changes: the
startup message and the bot instructions in `autoexec.cfg` name the commands this game has
(`maps`, `addbot`, `removebot`, `help <name>`, `cvarlist <start>`) in place of the other client's
and its server's, and leave out the crosshair and charset lists, whose pictures are not here; and
`listmaps` runs `maps`; `settings.cfg` keeps nQuake's `cl_bob 0` (no bob) but gives `cl_bobcycle`
and `cl_bobup` Quake's own 0.6 and 0.5 for its 0, so a bob a player turns on is one. The fourth is the installer's preset written out with its defaults.

nQuake's platform files (`linux/` and `macosx/` `ezquake/configs/platform.cfg`: the mouse device,
the video mode, the gamma) are not taken: nothing in nQuake's own start runs them, and the window
sets those itself.

## Licence

These files are nQuake's own work. nQuake's owner granted them to this repository under
GPL-2.0-or-later, the licence of `games/shooters_edge/` (its `LICENSE.md`). The rest of nQuake's
distribution (its maps, skies, crosshairs, textures and the client) is other people's work and is
not here.
