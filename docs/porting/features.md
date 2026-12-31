# Small features: a catalogue

The small things a player notices: an aid, a filter, an effect that tells them something, a check
that keeps a match fair. Each is one row: what it is, where its shared part lives, what a game adds,
which games have it, and its default. A NEW game goes down this list and, for each row, either fills
the game's hook (the feature then works in it) or names the row a gap in its row file. A feature
one game had and another did not is on in its own game and off in the others
(`docs/porting-games.md` § Improvements one game had).

"Both" is the first classic game and Quake II, from before the later games: a new game takes every
row. "Hook" is what a new game supplies. Which picture switch reaches which game, and why one does
not, is `games/shooters_edge/classic/enhance_games.cpp`, a row a switch; the new game adds its letter to
each.

## Play

| Feature | Shared | Hook | Games | Default |
| --- | --- | --- | --- | --- |
| The easy jump (`cl_speedjump`) | `genres/shooter/speedjump_assist.hpp` | its move's air law; the share by `speedjump-share` | both | off |
| The blast-jump helper (`sv_rjump`) | `genres/shooter/rjump_assist.hpp`, `server/rjump_rules.hpp` | its rocket's numbers | both | off |
| Aim help (`sv_aimhelp`) | `genres/shooter/aim_help.hpp`, `aim_turn.hpp`, `server/shot_help.hpp` | its hitscan weapons; `aim-bend` | both | off |
| Player aids granted by vote or admin | `engine/server/aids.hpp` | which aids it has | both | none granted |
| The quick weapon (`cl_quickweapon`) | `genres/shooter/quick_weapon.hpp`, `client/held/quick_fire.hpp` | its weapon keys (`hud::KeyedWeapons`) | both | off |
| Weapon groups (`cl_weapongroups`) | `genres/shooter/weapon_groups.hpp`, `client/held/weapon_groups.hpp` | its groups in the game row | both | off |
| Weapon preselection | `client/held/weapon_choice.hpp` | its weapon commands | both | as the game |
| Midair scoring | `genres/shooter/midair.hpp` | its blast weapons | both | a mode |
| Lag compensation (`sv_antilag` 1 or 2, `sv_antilag_projectiles`, `sv_antilag_max`, `sv_antilag_cover`, `cl_antilag`) | `genres/shooter/antilag.hpp` | its bodies by slot, the moment a shot names, its trace; its hitscan and, with 2 and projectiles, its missiles (`lag_place`, the rewound box; Quake III Arena: hitscan, `games/q3/server/q3_antilag.hpp`); its server's frame times, `sv_antilag_interp` | every game | off |
| Other players run forward (`cl_predict_players`) | `genres/shooter/predict.hpp`, `other-moves` | its move | both | on |
| Co-op companions | `shooterbots/companion.hpp` | its rules' buttons and exits | both | in co-op |

## Seeing

| Feature | Shared | Hook | Games | Default |
| --- | --- | --- | --- | --- |
| Weapons in other players' hands (`r_drawvweps`, `cl_novweps`) | `kits/morph/carry.hpp`, `games/shooters_edge/classic/vweps.hpp`, `client/world/world_models.cpp` | its model list and weapon index; stand-ins from its pack | both | on |
| Arrivals: spawn, respawn, teleport effects | `client/view/warps.hpp`, `app/effects.hpp`, `render/morph.hpp`'s `MorphWarp` | its own arrival effect (Quake II's lattice of specks, never another game's fog); `r_warps` adds dust | both | the game's own |
| An item's return | `app/effects.hpp` | its item-return event | Quake II (a burst of greens) | the game's own |
| A power's shell, an item's pulse (`r_powershells`, `r_itempulse`) | `games/shooters_edge/games/q2/defs/q2_look.hpp` | its powers' bits | both | on in Quake II, off in the first |
| Powers that change their item and their carrier (`r_powerups`) | `genres/shooter/powers.hpp`, `genres/shooter/app/power_skins.hpp`, `client/world/world_draw_powers.cpp` | a row a power in `classic/power_looks.cpp` (its model's file, the kind of power, two linear colours) and its carriers' bits as `WornPower` (`games/q3/defs/q3_worn_powers.hpp`); a game that draws its own things names them on its casters (`ThingsCaster::powers`, `power`). Its own shells, pulses and power lights stand down while it is drawn | every game but Wolfenstein, whose players hide | the switch |
| Signs over players' heads (`r_player_signs`) | `genres/shooter/signs.hpp`, `client/hud/signs.hpp` | what its protocol tells of a player: who calls out, types, went quiet, cannot be hurt, waits for help (`demo_signs`, `listen_signs`) | every game (Quake II: calls only) | off; always on in Quake III Arena |
| A mark over a flag's carrier (`r_carrier_mark`) | `client/hud/signs.hpp` | `ClientModule::carriers`: the effect bit, the picture, its size and height | every game with a flag | off |
| Blasts, blows and hard landings move the view (`v_jolt`) | `engine/camera/jolt.hpp`, `client/view/view_jolt.hpp`, `client/view/head_knocks.hpp` | its rules' blows and landings told (`knock_blow`, `knock_landing`), its blasts by kind; its own kick and dip left out while `view_jolt_strength()` is above 0 | every game | 1; 0 in classic mode |
| Your own body in your eyes (`v_body`) | `engine/camera/own_body.hpp`, `client/figures/own_body.hpp` | its figure's build: eyes, neck, chin (`ClientModule::own_body`) | every game | the switch |
| Bodies that fall limp (`v_ragdoll`) | `engine/ragdoll/`, `client/fallen*.cpp` (`fallen_meshes.hpp`: a game that draws its figures as meshes) | `corpse_marks`, `dying_acts`, `body_sounds` ([models](models.md)) | every game | the switch |
| Rooms lit by their lamps, lamps hung (`r_living`, `r_lamps`) | `kits/bsp/living.hpp`, `client/world/world_living.hpp`, `client/world/hung_lamps.hpp` | [picture](picture.md) § The rooms' light and their lamps | every game | the switch |
| The landing dip (`v_landdip`) | `engine/camera/first_person.hpp` | its fall kick | both | 0 in Quake |
| Gib, body and flame filters (`cl_gibfilter`, `cl_deadbodyfilter`) | `client/figures/model_filters.hpp`, `games/shooters_edge/classic/app/look.hpp` | its gib bit and death frames | both | off |
| Bodies burning in lava and slime (`r_burning`) | `client/effects/burning.hpp`, `render/body_burn.hpp` | its contents codes through `bsp::cell_at` | both | the switch |
| A round's hit and its hole, a blast's crater (`r_hits`, `r_decals`) | `engine/render/strike.hpp`, `client/effects/world_fx_strikes.cpp` | its shots' events, the round each stands for (`Effect::round`) | every game | the switches |
| Trails, energy balls, a barrel's smoke (`r_trails`) | `engine/render/strand.hpp`, `orb.hpp`, `client/effects/world_fx_trails.cpp`, `world_fx_orbs.cpp` | its missiles by kind (`Missile`) | every game | the switch |
| Spent cases (`r_shells`) | `engine/render/casing.hpp`, `client/effects/shells.hpp` | which gun throws which, and when (`Ejection`) | every game | the switch |
| Blood on walls and floors (`r_blood`) | `engine/detail/decals.hpp`, `hits.hpp` | its shots' events | every game | the switch |
| A burst body's blood (`r_blood_gibs` under `r_blood`) | `games/shooters_edge/app/gib_blood.hpp`, `client/effects/world_fx_blood.cpp` | its pieces bleeding (a model's trail flag or its gib bit), or its own burst event and marks (Quake III Arena's `games/q3/client/q3_effect_meshes_kept.cpp`) | every game | 1 (a body's worth) |
| Crosshair, its colour, size, ten shared styles (`r_crosshair`) | `engine/hud/crosshair.hpp`, `hud/crosshair.hpp` | its own crosshair meaning (`own` in Quake II) | both | the game's own |
| Speed, clock, frame rate, net graph (`scr_showspeed`, `scr_clock`, `scr_showfps`, `scr_netgraph`) | `engine/hud/corner_readouts.hpp`, `frame_graph.hpp`, `net_graph.hpp` | nothing | both | off |
| The HUD's layout and looks (`hud_style`, `hud_` cvars) | `engine/hud/layout.hpp`, `hud/layout.hpp` | its status snapshot | both | its classic bar |
| Screenshots and the gallery | `engine/capture/screenshot.hpp`, `gallery.hpp` | a key and a folder | both | on |

## Talking

| Feature | Shared | Hook | Games | Default |
| --- | --- | --- | --- | --- |
| Place names (`loc_dist`) | `games/shooters_edge/classic/locs.hpp`, `client/chat/place_names.hpp` | its loc files, else named off its items | both | the game row's reach |
| Team chat's codes and canned lines (`%w`, `%b`, `tp_name_*`, `f_` triggers) | `client/chat/team_chat.hpp`, `team_point.hpp` | its weapon names by its keys | both | on |
| What team messages mean, for bots and people | `kits/shooterbots/team_talk.hpp` | its wording (`say_text`, `parse_say`) | both | on |
| Chat ignore lists | `engine/console/chat_ignore.hpp`, `client/chat/chat_ignore.hpp` | its chat lines, hooked into its remote path | both | empty |
| Voice chat and `say_near` (`sv_voip`) | `engine/net/voice.hpp`, `games/q1/net/qw_talk.hpp` | its protocol ids, what a team is | both on our servers | off |

## Fair play

| Feature | Shared | Hook | Games | Default |
| --- | --- | --- | --- | --- |
| The speed check and its score | `genres/shooter/client.hpp`, `games/q1/net/qw_cheats.hpp`, `engine/net/guard.hpp` | its command timing | first | on |
| Fast clocks warned and kicked (`sv_speedcheck_warn`, `sv_speedcheck_kick`) | `engine/server/skew.hpp` | its command clock | both | the game's |
| Inputs off range, off grid, floods, future views | `engine/net/guard.hpp` | its input fields' ranges | engine protocol | on |
| The map's checksums | `games/q1/net/qw_mapsum.hpp`, `kits/bsp/md4.hpp` | its checksum rule | first | on |
| A flagged player named in the match report, banned by account | `engine/account/matches.hpp` | its report | both | on trusted servers |
| Chat floods, rename limits, idle drops, IP limits | `engine/server/guards.hpp`, `names.hpp`, `idle.hpp`, `admission.hpp` | nothing | both | the game's |

## Watching

| Feature | Shared | Hook | Games | Default |
| --- | --- | --- | --- | --- |
| The live map (`demo_map_timers`) | `engine/overview/`, `livemap/live_map.hpp`, `kits/bsp/app/overview_floors.hpp`, `kits/morph/overview_mesh.hpp` | items and respawn times, players' colours, a demo's entities; its module's `sample_recording`, which proves its players show (`client/demos/demo_players.hpp`) | every game | on TV and demos |
| Kill highlights on the seek bar | `engine/replay/highlights.hpp`, `client/demos/demo_highlights.hpp`, `demo_scan.hpp` | every player's stats in its multiview | both | on |
| Autotrack | `client/demos/demo_autotrack.hpp` | the same stats | both | on in multiview |
| Action replays (`demo_replays`), a live match rewound | `engine/replay/live_view.hpp`, `moment_feed.hpp`, `action_replay.hpp` | moments from the match's state, when each began, two weights a kind, a live recording it can seek (`demos.md` § Action replays and autotrack) | none yet (M146) | on |
| JOIN A GAME over the whole window: the servers, their columns, the selected one's players and settings | `engine/serverlist/server_browser.hpp`, `menu/servers_page.hpp`, `menu/servers_letters.hpp`, `menu/letter_sheet.hpp` | its status query, filters and whether its matches can be watched in its network row; its scoreboard for SPACE (`GameAdapter::hub_board`); its letters as a `LetterKit`, its map pictures and mode names as a `ServersSheet`'s hooks, from its own look (`OwnLook::servers`) | every game | on |
| DEMOS: every recording by map, mode, players, teams and final score | `engine/replay/library.hpp`, `engine/replay/recordings_page.hpp`, `client/demos/demo_board.hpp` | what its shared state lacks: `ClientModule::demo_board`; the page in its own look (`OwnLook::letters`) | every game | on |
| Its look and its scoreboard on the hub | `engine/hub/`, `hub/looks.hpp`, `client/hud/hub_board.hpp` | a `HubLook` row, `GameAdapter::hub_board` ([online](online.md)) | every game | on |
| The hub's radar | `engine/replay/radar.hpp`, `client/demos/demo_radar.hpp` | its multiview read | both | on |
| Following the top player as a spectator | `games/q1/net/qw_follow.hpp` | its spectator commands | first | a command |
| A demo as a video, captions | `engine/capture/`, `client/demos/demo_video.hpp`, `demo_caption.hpp` | its recording | both | a command |
| The demo benchmark | `client/demos/timedemo.hpp` | its recording | both | a command |

## Gaps (rows a game lacks today)

- Quake: footsteps (it ships no step sounds; remix carries them).
- Both: an item's return as an event in Quake II's recordings.
