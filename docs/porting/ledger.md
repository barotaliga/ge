# The ledger: what each game gave, what we left behind, what is ready

Why Shooter's Edge ports many games into one shell: every game is better at something, and once
its better part is in a shared layer, every game has it. Every game is also worse at something,
and that part is never carried into another game. This page is the running account. A port adds
its rows here in the PR that lifts or leaves each thing; each system's page has the details.

## What each game gave every game

### The first classic game (with its later clients, servers and community tools)

| Benefit | System | Now in |
| --- | --- | --- |
| Client prediction, other players run forward | movement | `genres/shooter/predict.hpp`; Quake II's own predictor |
| Extensions negotiated by bit, stock ends untouched | network | `games/q1/net/qw_ext.hpp` and the `ge` set in both games |
| Downloads, chunked, kept in the archive they came from | content, network | `engine/vfs/partial.hpp`, `games/shooters_edge/classic/content/downloads.hpp` |
| Multiview recordings, TV with a delay, relays, forward | demos | `engine/tv`, `engine/hops/forward`, each game's face |
| Seeking, speed, highlights, autotrack, the radar, the live map | demos | `genres/shooter/demo_transport.hpp`, `engine/replay`, `engine/overview` |
| Place names and team chat codes | features | `games/shooters_edge/classic/locs.hpp`, `client/chat/team_chat.hpp` |
| The quick weapon, weapon groups, preselection | features | `genres/shooter` |
| Chat ignore lists, console scripting | client | `engine/console` |
| Rates, bans, rcon, flood rules, overtime, timeouts, votes, prewar, the home map | server | `engine/server` |
| The server's settings browsed in the menu, votes starred and asked on leaving; stock servers read from their info and listings | server, client | `engine/server/sheet.hpp`, `games/shooters_edge/classic/server_sheet.hpp`, `menu/server_page.hpp` |
| Lag compensation for hitscan and missiles: levels, a cap, the box rewound, teleports never blended, cover reached since, a player's opt-out | network | `genres/shooter/antilag.hpp`, every game's server (Quake III Arena: hitscan) |
| Gib, body and flame filters | models | `client/figures/model_filters.hpp` |
| Stand-in pictures by name, alpha and all | content | the shared adapter calls |
| Accounts, masters, a website of live games | online | `engine/account`, `engine/hub` |

### Quake II (with its later fork)

| Benefit | System | Now in |
| --- | --- | --- |
| Coloured light | picture | `kits/bsp/app/bsp_draw.hpp` for any family with RGB lightmaps |
| A power's shell, an item's pulse | picture | `r_powershells`, `r_itempulse`; on in Quake II, off in Quake |
| The landing dip | movement | `engine/camera` (`v_landdip`) |
| Collision exact to the authored brush | maps | the one trace (`MoveWorld`'s `brushes`) |
| Weapons seen in other players' hands | models | `kits/morph/carry.hpp`; Quake's figure gets one built from its pack |
| Entity loop sounds | sound | the shared beds |
| Its fork's server settings: VIP slots, idle drops, speed-skew kicks, rename limits | server | `engine/server` |
| Footsteps | sound | Quake II; Quake in remix only (it ships no step sounds) |
| Faster rules frames (`sv_fps`) | server | Quake II's rules; the old beat kept for its world |
| Quake II's multiview recorder served live to relays over TCP (`mvdrecord`, the access lists with hits) | server, demos | Quake II's endpoint; the address list shared (`games/shooters_edge/classic/protocol/addr_list.hpp`), the streaming deflater the engine's |
| Quake II's multiview relay: other servers' streams and `.mvd2` files as channels, the Waiting Room, a chase view per viewer, chat with its flood rule | server, demos | Quake II's endpoint; the conversion's fork (`client/demos/demo_convert.hpp`) and the TV face's moves shared with any relay of a classic game |
| Quake II's later protocols (35, 36): the newer channel's pieces, a deflated signon, batched moves, a client's no-gibs and no-footsteps asks | net, server | Quake II's endpoint; the channel's pieces and the deflater shared (`games/shooters_edge/classic/protocol/channel.hpp`, `engine/core/deflate.hpp`) |
| The modern server's operator words (status tables, stuff lists, partial names, kickban) and player queries (`lag`, `sinfo`) | server | `engine/server/operator.hpp`, Quake II's endpoint; Quake's to mount |
| Stock maps' visibility mended, a map's entities from a file (`sv_vispatch`, `sv_entpath`) | maps, server | Quake II's server (`games/q2/server/q2_mapfix.hpp`) |
| Shots from the gun onto the crosshair's point (`aimfix`), a level machine gun (`g_machinegun_norecoil`), footsteps by pace (`g_footsteps`) | rules | Quake II's rules (`games/q2/server/q2_fight.cpp`) |
| The modern client's console words for every game: `_echo`, `text`, `complete`, `setu`, `sets`, `resetall`, `writeconfig`, `toggle` over a list, the clock macros, `draw` strings, local `play` and `stopsound`, `sizeup` and `sizedown`, Alt+Enter | client | `engine/console`, `engine/hud/draw_strings.hpp`, `engine/platform/window_cvars.hpp`, the shell |
| The connection's macros (`$cl_ping`, `$cl_lag`, the rates), `serverstatus`, the files' words (`path`, `dir`, `fdir`, `whereis`), `dns`, `net_stats` for every game | client | `engine/net/rates.hpp`, `engine/net/net_commands.hpp`, `engine/vfs/search_commands.hpp`, the shell's join |

### Quake III Arena (with Team Arena)

| Benefit | System | Now in |
| --- | --- | --- |
| Material scripts, skies and patches read once for every map family | picture, maps | `kits/bsp`, `classic/content/materials.hpp`, the skies' moods |
| Its bot library, bot maps grown from any level, and its personalities | bots | `kits/gen3`; in any game with `cr_bots q3` |
| Mods' own HUD and menus, run as shipped | mods | `kits/gen3`, the hosted-page seam |

### Return to Castle Wolfenstein

| Benefit | System | Now in |
| --- | --- | --- |
| The third generation's shared half split from its first game | all | `kits/gen3`, its shared words of the server and its script player |
| The menu language's reader | client | `kits/gen3` |
| Figures on bones, baked to whole-body runs any game can wear | models | `classic/figure_bones.hpp` |
| Rows a borrowed gun is told by (`LentArm`), so a new game lends its guns without code in the others | rules | `classic/lent_shots.hpp` |

### Ours, offered to every game

Classic enhance's switches (textures, light, liquids, sky, shadows, effects, models, sounds, room
acoustics); voice chat and `say_near`; the easy jump, the blast-jump helper, aim help; co-op
companions; saves of the whole running game; C++ mods on any rules; bots that learn from people's
recordings; one config for the series; ranked ladders and matchmaking; a demo as a video with sound;
signs over players' heads and a mark over a flag's carrier (`r_player_signs`, `r_carrier_mark`);
the campaign's episodes opened one after another (`sv_episodes_in_order`, off by default: the
original opens them all).

## What we left behind

| Drawback of the original | Game | Left behind by |
| --- | --- | --- |
| Game logic in a scripting language, or a native library that can do anything | both | our rules in C++; the VMs and the library host only for the community's mods |
| A fixed 8-bit picture | both | the modern look; the classic look kept by choice |
| Other players seen at the server's 10 Hz | Quake II | moves between frames and run forward, for our client |
| Figures stepping at 10 Hz | Quake II | eased in the window, blended between frames |
| A server's own move mispredicted | both | the move's feel told by `move-feel` |
| A speed cheat gaining time | both | cut to the time that passed, scored, named, banned by account |
| A demo watched only from the start | both | keyframes and seek |
| One format a game, unreadable elsewhere | both | conversion; replay file v2 as the shared form |
| Downloads written loose, lost on a drop | both | partial archives |
| A disc in the drive for music | both | the soundtrack ripped once to FLAC |
| One config a game, a name two ways | both | one series config, synonyms per game, `own` meanings |
| A newer game's look leaking into an older one by a shared name | both | the cvar layers |
| Collision only on fixed hull sizes | Quake | hulls from brushes, one trace |
| Waypoints hand-made per map | both | nav proven by the move |
| A name anyone can take | both | names reserved per account |

What is NEVER a drawback to fix: a game's own numbers (its move, its weapons' damage and timing,
its monsters), its look in the classic look, and its protocol on the wire to a stock end. Those are
the game, and a remix or a switch changes them only when the player asks.

## Ready for the next games

What the next two families find already built: Doom 3 with Quake 4 after it (rooms and portals, every
light per pixel; their engine half in a kit of their own, `kits/gen4`), and the sector family (Doom and
Doom II, Wolfenstein 3D). READY: built and tested for the games already in and expected to serve
unchanged; PART: a piece exists; NONE: nothing yet.

| System | Doom 3 and Quake 4 | The sector family |
| --- | --- | --- |
| Content | PART: zips in name order (`engine/vfs`), discs and update archives read; no content row | NONE: `engine/vfs/wad.hpp` reads Quake's `WAD2`, not the family's archives, and `palette.hpp` Quake's one palette, not its 14 |
| Maps | NONE: no tree and no lightmaps to read; the rooms, portals and collision files are the kit's. The one map view and the trace are what they fill | PART: the map compiler builds a brush map from source, so the converter (`docs/porting-sprite-games.md`) writes source only |
| Picture | PART: modern lights with shadows (`engine/render/lamp_shadows`, `lights`), mirrors, glass and fog; every surface lit ONLY by its lights, each shadowed, is the largest new piece and the engine's | NONE: sector light, sprites in the world |
| Material scripts | PART: `classic/content/materials.hpp`'s stages; conditions and per-light stages NONE | not needed |
| Models | PART: skeletons skinned on CPU and GPU (`engine/assets`), Return to Castle Wolfenstein's figures on bones; the format's reader NONE | NONE: sprites in eight rotations |
| Held weapons | READY: drawn like any mesh, `kits/morph/carry.hpp` in others' hands; its sheet a new row | NONE: a 2D path |
| Screens in the world | NONE: a page drawn on a surface and clicked by the aim. The menu language's reader (`kits/gen3`) is the nearest thing | not needed |
| Sound | PART: beds, occlusion, room acoustics; WAV, FLAC, OGG and MP3 read for sounds and music (`classic/content/sound_files.hpp`); its sound scripts NONE | NONE: its sound lumps |
| Movement | PART: `kits/gen3/body_move.hpp` shows how a move's steps are shared; its facts first | PART: the same |
| Network | NONE for its own protocol; our native one, the browser, masters and downloads READY | NONE: lockstep exists in `engine/net` |
| Server | READY: the core, operators' words, votes, rates, recordings pushed | READY: the core |
| Rules and mods | NONE: its game script is a third program form beside `kits/quakec`' two | NONE |
| Remix both ways | READY: the parts and the one path (`docs/porting-games.md` § Remix); a game adds its files to the tables there | READY for the parts; pictures against meshes planned (`docs/porting-cross-remix.md`) |
| Client, menus, settings, HUD | READY: the module tables ([`hooks.md`](hooks.md)), the one config, the quality ladder, layouts | READY: the same |
| Deaths, blows, lamps, staged pictures | READY: ragdolls off a skeleton, `v_jolt`, `r_lamps`, `se-stage` rows | PART: a picture has no skeleton |
| Demos and TV | READY: the transport, TV, our own replay files, replays, DEMOS' board; its own format NONE | the same |
| Bots | PART: the shared bots need a way over its maps: `WaySearch` walks any trace, no nav file needed | PART: nav over the converted map |
| Online | READY: accounts, hub looks and boards | READY |
| Shared features | per row of `features.md` | per row |
