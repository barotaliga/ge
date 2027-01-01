# Rules and mods: the runner, our rules in C++, community mods, campaign, co-op, saves

What a game IS once its files are open: its rules (items, weapons, damage, movers, monsters,
deathmatch, the campaign), the runner a host steps them through, the community's mods in whatever
form they shipped, the engine's own C++ mods stacked on any game's rules, co-op and its
companions, and saves.

## Shared

| Layer | File | What it gives |
| --- | --- | --- |
| Engine | `engine/mod/` (`abi.hpp`, `loader.hpp`, `manifest.hpp`, `signature.hpp`, `wasm/`) | C++ mods: the C ABI, the package and its manifest, the loader; the store form as a WebAssembly module (`docs/mods.md`) |
| Engine | `engine/save/` | The save file: chunks, the state described once (`docs/saves.md`) |
| Shooter kit | `genres/shooter/program.hpp`, `entity.hpp`, `physics.hpp`, `push.hpp`, `area.hpp` | The game-program seam (hooks by function number, the globals the loop sets), the entity pool, the physics frame, pushers, the area tree |
| Shooter kit | `genres/shooter/rules_world.hpp`, `bot_view.hpp` | The rules' world every game's rules fill (lists, clients, rows); what a bot sees of it |
| Progs plugin | `kits/quakec/vm.hpp`, `file.hpp`, `layout.hpp`, `extensions.hpp`, `stdlib.hpp`, `qc_strings.hpp` | THE QC VM for community mods' bytecode: loader and checker, the layouts by program form, the extension registry, builtins |
| Progs plugin | `kits/quakec/qvm.hpp` | The compiled-module VM: a mod shipped as a module, run sandboxed |
| Progs plugin | `kits/quakec/native.hpp`, `qc_compile.hpp`, `tool.hpp` | A native program (a progs whose functions are C++); the QC compiler for tests and fixtures; `ge qc` |
| Classic plugin | `games/shooters_edge/classic/item_tables.hpp`, `item_roles.hpp`, `coop.hpp` | The item tables' shapes; items as shared roles (remix lays one game's as another's); the co-op settings both games share |
| Classic plugin | `games/shooters_edge/games/q2/defs/q2_arms.hpp` | Quake II's weapons as data and steps: the hand, the frames, damage, spreads, knockback, samples, effect names, obituary words; stepped by Quake II's rules and by the classic rules under remix |
| Classic plugin | `games/shooters_edge/games/q1/defs/q1_arms.hpp` | Quake's weapons' numbers that live in their shots (the axe's delay, pellets and spreads, spikes and barrels, the grenade's throw and fuse, the rocket's hit, the beam and the discharge), the view models' fire runs, the hits' look names; read by Quake's own rules and by Quake II's rules under remix |
| Classic plugin | `games/shooters_edge/games/q1/defs/q1_body.hpp`, `q2_body.hpp` | Each game's armour (shares, counts, the take rule), health and ammunition amounts, carry limits; read by its own rules and by the other's under remix |
| Classic plugin | `games/shooters_edge/games/q3/defs/q3_arms.hpp`, `q3_trajectory.hpp` | Quake III Arena's weapons as rows and steps: the clock a shot adds, damage, reach and spread, the missiles' rows, the muzzle, the game's random numbers, a bullet's end, the shotgun's pattern from a seed, a missile launched and bounced; a trajectory's place and rate at a time |
| Classic plugin | `games/shooters_edge/games/q3/defs/q3_body.hpp` | Quake III Arena's body: a hit's take, push and armour, the battle suit, blasts by distance, what an item gives and when it returns, the second's regeneration and decay, the spawn's loadout |
| Classic plugin | `games/shooters_edge/games/q3/defs/q3_item_roles.hpp` | Quake III Arena's map items as shared roles, both ways |
| Classic plugin | `games/shooters_edge/games/q3/defs/q3_arms_cases.hpp` | The recorded cases that hold the three rows above and the item table to the game's own code |
| Shell | `games/shooters_edge/games/q2/server/q2_quake_arms.hpp` | Quake's eight weapons fired whole by Quake II's rules (`cr_items q1`): the kit, the items by role, the shots, the missiles, the view model's frame, the obituaries |
| Shell | `games/shooters_edge/server/rules_runner.hpp` | THE RUNNER: `RunnerCalls`, a table a program form fills, and `RulesCommon` every runner keeps; C++ mods laid over any runner |
| Shell | `games/shooters_edge/games/q1/server/qc_server.hpp`, `catalogue.hpp`, `builtins.hpp`, `rules_world.hpp` | The QC runner: the full builtin catalogue, `checkextension`, the rules' world filled |
| Shell | `games/shooters_edge/games/q1/server/qvm_server.hpp` | The compiled-module runner |
| Shell | `games/shooters_edge/games/q1/server/` (`arena.hpp`, `campaign.hpp`) | OUR OWN RULES in C++ as native programs: the arena's deathmatch and the campaign, over the classic server's calls typed for C++ (`server/rules_calls.hpp`) |
| Shell | `games/shooters_edge/games/q1/server/campaign.hpp`, `campaign_episodes.hpp`, `campaign_save.hpp`, `q1_save.hpp` | The campaign host: maps in a chain, episodes, saves on `engine/save`, the classic text save |
| Shell | `games/shooters_edge/sim/mod_api.hpp`, `mod_host.hpp` | A C++ mod's hooks and services over the program seam |
| Shell | `games/shooters_edge/profiles/arsenal.hpp`, `items.hpp`, `words.hpp` | A game's weapons and armour, items and server words as data rows |
| Shell | `client/listen/coop_mode.hpp` | Co-op: the mode; companions are standalone bots (`bot/`, `docs/sebot.md` § Co-op) |

## Each game's

| | Quake | Quake II | Quake III Arena | Later: the sector family |
| --- | --- | --- | --- | --- |
| Our rules | `rules/arena.hpp`, `rules/campaign.hpp` (C++ native programs) | `games/q2/server/q2_server.hpp` and its `q2_*` files (items, combat, fight, map, targets, monsters, poses, campaign, screens, gibs, save) | `games/q3/server/q3_rules.hpp` and its files: the arenas, the team modes, the single-player ladder | its rules in C++ |
| Community mods | QC bytecode on the VM (`qc_server.hpp`); compiled modules (`qvm_server.hpp`) | its native game library hosted unchanged (`games/q2/server/q2_native.hpp`) | its compiled modules on the module VM; native libraries | none (its mods are data) |
| C++ mods | the program seam (`sim/mod_host.hpp`) | laid over its own entities (`games/q2/server/q2_mods.hpp`) | the seam | the seam |
| Saves | `campaign_save.hpp`, the classic text save | `games/q2/server/q2_save.hpp`; a game library's own by its files (`games/q2/server/q2_native_save.cpp`) | | |

## Adding a game

1. A reader's facts on the rules (`porting/shooters-edge/<game>-rules.md`): items, weapons' numbers
   and timing, damage, movers, monsters, the campaign. Numbers come from the game's own program and
   files, never typed from memory.
2. The rules in C++ on a runner: a new `RunnerCalls` table over `RulesCommon` when the game keeps
   its own entities (Quake II's), else the program seam. NEVER QC of our own.
3. Data a rule needs from another game's rules is header-only data (a roster, a pose table) so
   either rules library reads it without linking the other's code.
4. Its items as roles (`item_roles.hpp`), its arsenal and words as rows (`profiles/`).
5. The community's mod form: a runner for it if the VM exists (the module VM does), else named
   and passed over (`runs_form`), never read as another form.
6. C++ mods laid over its rules at the same hook points.
7. Played by bots with a golden digest; labs as `se-q2-fight` and `se-q2-coop`.

## Brought and left behind

| Benefit, now every game's | From | Layer |
| --- | --- | --- |
| Co-op with companions who follow, defend and press buttons | ours, over both campaigns | `shooterbots/companion.hpp` |
| Saves of the whole running game, bit for bit | ours | `engine/save` |
| Quake II's monsters in Quake's campaign and back | ours | `rules/campaign_q2.hpp`, header-only rosters |
| Quake II's weapons whole in Quake's rules | ours | `games/shooters_edge/games/q2/defs/q2_arms.hpp`, `rules/common_q2_arms.cpp` |
| C++ mods stacking on any game's rules | ours | `engine/mod`, the seam |
| Mod extensions checked by name | Quake's later engines | `kits/quakec/extensions.hpp` |

| Drawback left behind | How |
| --- | --- |
| Game logic in a scripting language | our rules in C++; the VMs only run the community's bytecode |
| A native game library that can do anything on the machine | hosted for compatibility; our own mods sandboxed in the store form |
| A server that is one program form only | a runner table: any form on any host |

## Gaps

A game library's single player (a mission pack's) keeps its levels in the unit and saves by the
library's own files packed into the engine's save; a frame cut to what a client sees is open.
A rotating brush model is one turned brush in every game (`genres/shooter/turned.hpp`): Quake II's
server and its client's prediction trace it in its own frame, the frame every game draws it
turned in (Scourge of Armagon's spinners, Quake II's fans and hinged doors). 
Quake II's single-player playthrough stuck at breakable glass. Quake's single player against the original: the
ranked list in `porting/shooters-edge/q1-sp-gaps.md`, every row landed but the two kept by
choice (the fixed 1/72 s step and co-op switched on during a map). Co-op on every campaign map
(joins, a death, a leave and rejoin, the keys, the exit, the ending) is held by `se-coop-sweep`.
The liquids (lava and slime's ticks and clock, the sounds going in and out, the burns' cries, the
gasp, drowning that grows, the liquid slowing a swimmer) are held to Quake's own program by
`se-dive`; the ticks are the harm rows of `genres/shooter/liquid_harm.hpp`. Quake II's second gap
list (`porting/shooters-edge/q2-gaps2-rules.md`) has its rank-1 rows landed: the obituaries, the
death, join, leave and limit lines word for word, the next map, the spawn discs, co-op's spots and
its carried state over the network.

Quake and QuakeWorld as a whole: `porting/shooters-edge/q1-ledger-*.md` (four halves) list every command,
setting, builtin, message, menu page, entity, item, weapon and deathmatch rule of the stock
releases, marked done, missing or not taken, and is THE gap list (its missing count only goes
down). Quake's deathmatch without a mod of its own plays the arena's rules in C++ with Quake's
own on top (`games/q1/server/rules_common_quake.cpp`), switched on by the local info `rules q1` that the game's
profile writes (`GameProfile::arena_rules`): the body's pain, firing and death frames, the cries,
gibs and the four corpses kept, the spawn drawn at random with its flash, the kill command, the
damage order and the teamplay modes, each mode's respawn times and weapon stay, the weapons'
numbers and sounds, the liquids' sounds and drowning, the keys and key doors, the secrets,
relays and counters, the exits, the intermission and the next map, and the kit carried to it.
The third fill adds the rest of the rules a deathmatch player meets: a door's crush credited to
whoever opened it, the pentagram against a telefrag ("Satan's power"), the quad and ring dropped
by the info keys `dq` and `dr` with everyone told who lost and who recovered them, the switch to
the best weapon after ammunition, the OctaPower's own warning, a spectator's impulse 1 through the
spots, named lights that switch and the fluorescent ones that hum, triggers with an angle or with
health, and a body that slows on the ground (`tests/shooters_edge_arena_quake_test.cpp`).
The arena's own rules, its digests and its pins are unchanged without the switch; `se-quake-dm`
plays both from one seed.

Quake II's mission packs play their rules in C++ beside the base game's, behind the pack switch
(`games/shooters_edge/games/q2/defs/q2_pack.hpp`: the game folder picks it). A pack's items, weapons, shots, monsters and
map things are rows that carry their pack, and only that pack registers their models and sounds,
so the base game's lists, goldens and digests do not move. What two games share is one table:
the timed powers (`games/shooters_edge/games/q2/server/q2_powers.hpp`: the quad, The Reckoning's dual fire, invulnerability,
the suit and the rebreather, each with its tint, warning, shell and drop rule) feed the timer, the
view's tint, the shell, the drops and `use` alike. The Reckoning's rules are in
`games/q2/server/q2_reckoning.hpp` (its map things, its thinking shots, the trap) and `games/q2/server/q2_choose.cpp`
(its weapon cycle and the hyperblaster and railgun toggles); the item and ammunition tables are
saved length first, so a pack's rows never break an older save. Ground Zero's deathmatch modes are
in `games/q2/server/q2_gz_tag.cpp`: tag (`gamerules 2`: one token, its holder scoring 3 a kill and his
killer 5, blows without him a quarter less) and `randomrespawn` (a taken item back as another of
its kind). Each is a hook the shared rules call (the kill's score, a blow, an item's touch and
return, the scoreboard) that does nothing outside the pack. Dissolution of Eternity's tag runs in
its own QC program, so the two share no code.

## Labs and tests

`se-baseline`, `se-quake-dm`, `se-campaign`, `se-coop`, `se-coop-episode`, `se-coop-sweep`, `se-dive`, `se-q2-fight`, `se-q2-coop`,
`se-q2-save`, `se-q2-unit`, `se-mod`, `se-qvm`, `qc`, `mod`; `tests/shooters_edge_rules_runner_test.cpp`,
`tests/shooters_edge_quake_rules_test.cpp`, `tests/shooters_edge_remix_q2_arms_test.cpp`; `q3-arms`,
`tests/classic_q3_arms_test.cpp`, `tests/classic_q3_body_test.cpp`, `tests/classic_q3_item_roles_test.cpp`.

## Lessons

- A second rules runner reads the map's own entities, mirrors its world into the loop's entities,
  and counts the host's time by the call. Every field the loop reads must be in the mirror, or it is
  silently zero.
- The window asks the rules' world or a runner's trait, never which runner it is.
- A monster swapped whole is the other game's numbers as data in the played rules' own shape.
- A weapon swapped whole steps the other game's hand at that game's rate (Quake II's ten steps a
  second, on a clock that adds its step rather than restarting it), so its period holds on any
  server frame rate; a row's refire only describes it.
- A game's own rules on shared rules go behind one switch the game's profile writes, read once a
  frame; every branch tests it, so the shared rules' digests stay put without it.
