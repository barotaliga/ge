// THE ARENA'S DECLARATION: the deathmatch's own globals and functions after the shared ones
// (common_decl.hpp), the enums the rules index by, the arena's view of the server's calls (`A`),
// and the glue only the arena has. Internal to games/shooters_edge/rules.
//
// ge:summary The arena's declaration: its own lists, enums, the rules' view and glue (internal)
// ge:keywords arena native-arena declaration x-list globals functions
// ge:skill quakec shooter
// ge:test tests/shooters_edge_arena_rules_test.cpp
#pragma once

#include <cstdint>

#include "shooters_edge/games/q1/server/rules_common_decl.hpp"

namespace shooters_edge::server::rules::arena {

// THE ARENA'S OWN GLOBALS (the multiplayer form has no `deathmatch` or `teamplay`: the program
// declares them, and the server and the bots find them by name).
#define SE_ARENA_GLOBALS(X) \
  X(deathmatch, kTypeFloat) \
  X(teamplay, kTypeFloat)   \
  X(clock_said, kTypeFloat) \
  X(team_a, kTypeString)    \
  X(team_b, kTypeString)    \
  X(frags_a, kTypeFloat)    \
  X(frags_b, kTypeFloat)    \
  X(next_map, kTypeString)  \
  X(intermission_exit, kTypeFloat)

// THE ARENA'S OWN FIELDS: a level exit's `map`, an intermission spot's `mangle`.
#define SE_ARENA_FIELDS(X) \
  X(map, kTypeString)      \
  X(mangle, kTypeVector)   \
  X(count, kTypeFloat)     \
  X(items2, kTypeFloat)

// THE ARENA'S OWN FUNCTIONS by name (the C++ `main_hook` is the program's `main`).
#define SE_ARENA_FUNCTIONS(X)                         \
  X(main_hook, "main")                                \
  X(StartFrame, "StartFrame")                         \
  X(SetNewParms, "SetNewParms")                       \
  X(SetChangeParms, "SetChangeParms")                 \
  X(worldspawn, "worldspawn")                         \
  X(info_player_deathmatch, "info_player_deathmatch") \
  X(info_player_start, "info_player_start")           \
  X(info_intermission, "info_intermission")           \
  X(path_corner, "path_corner")                       \
  X(trigger_changelevel, "trigger_changelevel")       \
  X(changelevel_touch, "changelevel_touch")           \
  X(item_key1, "item_key1")                           \
  X(item_key2, "item_key2")                           \
  X(trigger_relay, "trigger_relay")                   \
  X(use_targets, "use_targets")                       \
  X(trigger_secret, "trigger_secret")                 \
  X(secret_touch, "secret_touch")                     \
  X(trigger_counter, "trigger_counter")               \
  X(counter_use, "counter_use")                       \
  X(SpectatorConnect, "SpectatorConnect")             \
  X(SpectatorDisconnect, "SpectatorDisconnect")       \
  X(SpectatorThink, "SpectatorThink")                 \
  X(item_sigil, "item_sigil")                         \
  X(sigil_touch, "sigil_touch")

#define SE_X(name, ...) g_##name,
enum Gl : uint8_t { SE_COMMON_GLOBALS(SE_X) SE_ARENA_GLOBALS(SE_X) kGlobalCount };
#undef SE_X
#define SE_X(name, ...) f_##name,
enum Fd : uint8_t { SE_COMMON_FIELDS(SE_X) SE_ARENA_FIELDS(SE_X) kFieldCount };
#undef SE_X
#define SE_X(name, ...) s_##name,
enum St : uint16_t { SE_RULES_STRINGS(SE_X) kStringCount };
#undef SE_X
#define SE_X(name, ...) fn_##name,
enum Fn : uint8_t { SE_COMMON_FUNCTIONS(SE_X) SE_ARENA_FUNCTIONS(SE_X) kFunctionCount };
#undef SE_X

// Where an effect's bytes go: the multicast buffer, sent by `multicast`.
constexpr float kMsgEffect = 4;

// THE RULES' VIEW of the server's calls: the program's view (server/rules_calls.hpp's `Own`) over
// the arena's enums; `deathmatch` is the program's own global here.
struct A : Own<Gl, Fd, St, Fn> {
  explicit A(const se_rules_call_v1& c) : Own(c) {}
  // The program's own here; the single-player form's own in the campaign.
  float deathmatch() const { return g(g_deathmatch); }
};

#include "shooters_edge/games/q1/server/rules_common.inc"

// THE ARENA'S OWN GLUE.
int32_t game_variant(A& q, int32_t stem, int32_t a, int32_t b, int32_t c, int32_t d);

#define SE_X(name, ...) void name(A& q);
SE_ARENA_FUNCTIONS(SE_X)
#undef SE_X

}  // namespace shooters_edge::server::rules::arena
