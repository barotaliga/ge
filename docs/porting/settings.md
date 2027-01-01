# Settings and commands: how a game's cvars are ported

How a classic game's console settings and commands come over: the census of what the game has, the
gaps against what we have, the rounds that build them gameplay first, and the name check before
each round. The rules a name follows (layers, one name one meaning, synonyms, `same` and `own`, one
config for the series, a game's own value over the common one) are `docs/porting-games.md` § Placing
a setting or command and § One name, one meaning, and `docs/console.md` § Layers; this page is the
procedure.

## Shared

| Layer | File | What it gives |
| --- | --- | --- |
| Engine | `engine/console/cvar.hpp` | Cvars in layers (`CvarLayer`, `Overlap::same` and `own`), synonyms (`Cvars::add_synonym`), clashes recorded, `drop_layer` |
| Engine | `engine/console/console.hpp` | Commands, their synonyms (`Console::add_command_synonym`), aliases, exec |
| Engine | `engine/console/cfg.hpp`, `cfg_tidy.hpp`, `catalog.hpp`, `words.hpp` | Startup order, saving one part, scopes (`<game>:name`), tidy configs, the catalog, each setting's words |
| Engine | `engine/server/config.hpp` | The server's settings in layers (`server.md`) |
| Shooter kit | `genres/shooter/settings.hpp`, `controls.hpp`, `mouse_feel.hpp` | The shooter's shared settings |
| Engine | `engine/console/ruleset.hpp` | Rulesets: settings locked or kept in a range and commands refused under a named ruleset (`Cvars::lock`, `Console::gate_command`) |
| Classic | `games/shooters_edge/classic/rulesets.hpp` | One shared list of everything we add that gives an advantage the original lacks; `competition` in every game and each league's ruleset built on it (§ Rulesets); the ruleset in user info (`*rsn`, `rsn`), the `f_ruleset` answer |
| Shell | `games/shooters_edge/net/remote_rulesets.hpp` | The ruleset on a server joined: the book by game, locked while joined, the answers said |
| Shell | `games/shooters_edge/client/window/cvar_layers.cpp` | `add_first`, `add_q2`: each game's layer and `GameBindings` |
| Test | `tests/shooters_edge_cvar_layers_test.cpp` | Fails on any undeclared meeting of two layers, for every game |

## Adding a game: the procedure

1. **The census.** A reader (`README.md` § Who reads the source: the game's source read
   directly for a GPL game's settings, which register in GPL directories; a setting bound for the
   engine's layer is settled through the clean room) lists the game's client settings and
   commands (name, default, range, what it does, saved or not) into `porting/shooters-edge/<game>-client-inventory.md`,
   and its server's into `<game>-server-inventory.md`. A fork that matters gets a delta note of its
   own (`q2-client-fork-delta.md`). Each fact is tagged original release or later fork.
2. **The meanings.** For every name another game or a lower layer already has, the reader settles
   what it means in each game (`porting/shooters-edge/cvar-meanings.md`): same thing, another
   default, another spelling, another meaning, or unsettled.
3. **The gaps table** (`porting/shooters-edge/<game>-client-gaps.md`, `<game>-server-gaps.md`): one
   row a name with what we do, its layer and its round.
4. **The rounds**, ranked: gameplay first (movement, prediction, mouse feel, weapon choice), then
   chat and scripting, then view, HUD, teamplay and network, cosmetics last.
5. **The name check** before each round: the names and their layers checked against every other
   game's, so no round lands a clash or a second name for one thing.
6. **Build the round**: each name in the lowest layer whose games all mean the same by it; record it
   in the row file (`docs/goals/<row>.md`) and the gaps table.

## The rules in brief

- Two spellings of ONE thing: one setting in OUR name (the terse, established style), each game's
  spelling a synonym in its own layer (`ignore_tv` with `ignore_qtv` a synonym;
  the command `reset` with `cvar_reset`).
- Meanings that differ at ANY value are two settings (Quake II's `cl_noskins 2` and our
  `noskins 2`).
- A shared name that means something else in one game is `own` in that game. A synonym cannot
  shadow a live cvar: Quake II's `cl_maxfps` (its move rate) must be `own`, and its `r_maxfps`
  becomes a synonym of our frame cap.
- A per-game default is a `same` row: Quake II walks at 200, Quake at 400.
- A setting only one game can use lives in that game's layer even when shared code reads it
  (`cl_predict_crouch`, `cl_noskins`, `hand` in Quake II's).
- A feature one game had and another did not: on in its game, off in the other (`ledger.md`).

## Rulesets

- A new game has `default` and `competition` with no code: its module leaves
  `rulesets` unanswered and the shared book is its own. It writes a book of its own only for its
  leagues' rulesets, each `join(kOurs, ...)`, `competition` second. What it owes: its settings
  page's RULESET row, its server's `sv_ruleset` (`ge::server::ruleset_refusal` at the connect,
  `ruleset` in the server info) and its player's ruleset in the user info (on `kits/gen3`
  games the join sends it already). Check with `rulesets competition` in the console that every
  lock names a setting; what the original game has of its own (its shadows, its see-through
  water) is not on the list.
- While a player only watches (a recording, TV) the ruleset holds no setting; it holds again from
  the frame he joins a server (`remote_only_watching`, `watching_rulesets`). A spectator on a live
  server keeps every limit: he could tell a player what he sees.
- A NEW SETTING THAT SHOWS OR DOES MORE FOR A PLAYER THAN THE ORIGINAL DID goes on that shared
  list (`kOurs` in `classic/rulesets.cpp`) in the same change, whichever game it was made for.
- THE MODERN PICTURE IS ALLOWED, WHAT IT WOULD GIVE AWAY IS NOT: a ruleset keeps the level's own
  reflections (`r_mirrors 2`) and shadows, and holds what would tell of a player, an item or a
  shot out of view: their reflections, their shadows (`r_shadows_live 0`, whatever the light, a
  rocket's too), their light reaching further than the game's (`r_fx_lights_reach 0`) nor made bold (`r_fx_lights_bold 0`), liquids
  clearer than the map (`r_water_clear 2`), the room over the water seen by a swimmer
  (`r_water_under 0`), a blast bending round them (`r_explosions_bend` 1 at most). An effect that draws players or items asks these.

## The common names across the games

Once a game's own rounds are done, its names are checked against every other game's for the ONE
THING two games keep under two settings: `porting/shooters-edge/common-settings.md` is that audit
for Quake, QuakeWorld and Quake II (every name of the five reference sources, the 190 the games
share, each with our name, its layer and its status). A lift moves the setting to the lowest layer
its games share (bound to one field every game's code reads), makes each game's spelling a synonym
in its layer and its default a `same` row, and flips the audit's row.

## Gaps

- The common names left to lift, by batch: the graphs and the 2D switch (B4), the server's
  `cheats`, recording size and port (B5).
- `toggle` (flips in one game, cycles in the other): a per-game command layer.
- The move rate: Quake II's `cl_maxfps` as `own`.

## Lessons

- Adding user info grows the connect packet and moves the net labs' digests; prove it is the only
  cause by taking the line out and running the labs again.
- The precheck's digest gate can run out of memory (signal 9): run the labs it reached again with
  `xargs -P 3` before trusting the failures.
- A shared cvar takes its default from the game's settings, and its help words follow.
- A user info setting both games have (`rate`, `password`) lives in the classic layer with
  Quake's default; Quake II declares it `same` with its own. A change while joined is told the
  server at the next frame (Quake's `setinfo`, Quake II's whole user info again).
- A meta-cvar sets values under the explicit ones.
- Player text has no backticks and no `next:`.
- A ruleset locks a setting by the name its game's clients know (`r_drawparticles`): when ours is
  another name, the lock does nothing until that name is a synonym of ours (`Cvars::find` follows
  whole synonyms). Check every locked name resolves after a lift.
- A setting registered by only one game's layer and moved to a shared one must leave the game's
  "set aside" resets (`add_first`'s) and its `GameBindings` pointer with it, or loading the other
  game puts the player's value back to a default.
- A setting registered twice in ONE layer keeps the first registration's field: the second
  `bind` is ignored, not merged. To read a setting another file of the same layer owns, keep its
  `Cvar*` (`Q2Session::dist` reads `cam_dist`) instead of binding it again.
- Matching names across games by spelling finds only part of the pairs: Quake II's `con_height`
  is QuakeWorld's `scr_consize`. Pair by what each does, from both ledgers' descriptions.

## Wish

`ge server rules --game=<id>` and `ge cvar layers --game=<id>`: every rule and setting a game sees,
with its synonyms, layer and default, instead of grepping three tables (`docs/goals/ge-backlog.md`).
