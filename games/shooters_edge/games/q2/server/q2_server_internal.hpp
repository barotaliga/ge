// Quake II's runner, the parts its files share: the constants, the small helpers and the
// calls one file makes into another. Not part of the public API (q2_server.hpp).
//
// ge:summary Quake II's runner: the helpers and cross-file calls of q2_server*.cpp
// ge:keywords q2 q2-runner runner-helpers
// ge:skill shooter
// ge:test tests/shooters_edge_q2_server_test.cpp
#pragma once

#include "shooters_edge/games/q2/server/q2_server.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "bsp/light_probe.hpp"
#include "bsp/map.hpp"
#include "bsp/trace.hpp"
#include "core/libm/libm.hpp"
#include "core/num.hpp"
#include "core/num_text.hpp"
#include "core/prng.hpp"
#include "quakec/text.hpp"
#include "shooters_edge/classic/coop.hpp"
#include "shooters_edge/games/q2/server/q2_actor.hpp"
#include "shooters_edge/games/q2/server/q2_arena_arms.hpp"
#include "shooters_edge/games/q2/server/q2_bar.hpp"
#include "shooters_edge/games/q2/server/q2_blend.hpp"
#include "shooters_edge/games/q2/server/q2_campaign.hpp"
#include "shooters_edge/games/q2/server/q2_commands.hpp"
#include "shooters_edge/games/q2/server/q2_fight.hpp"
#include "shooters_edge/games/q2/server/q2_gz.hpp"
#include "shooters_edge/games/q2/server/q2_lines.hpp"
#include "shooters_edge/games/q2/server/q2_map.hpp"
#include "shooters_edge/games/q2/server/q2_mods.hpp"
#include "shooters_edge/games/q2/server/q2_monsters.hpp"
#include "shooters_edge/games/q2/server/q2_powers.hpp"
#include "shooters_edge/games/q2/server/q2_quake_arms.hpp"
#include "shooters_edge/games/q2/server/q2_save.hpp"
#include "shooters_edge/games/q2/server/q2_screens.hpp"
#include "shooters_edge/games/q2/server/q2_spectate.hpp"
#include "shooters_edge/games/q2/server/q2_targets.hpp"
#include "shooters_edge/server/rjump_rules.hpp"
#include "shooters_edge/server/shot_help.hpp"

namespace shooters_edge::server {
namespace gc = ge::classic;

namespace detail::q2_server {
// The weapon impulse `n` picks (1 the first): with Quake's weapons worn, Quake's `n`th.
inline int impulse_weapon(const Q2Server& s, int n) {
  return sq_arsenal_first(s.worn_arms) + n - 1;
}

namespace num = ge::core::num;
namespace con = ge::console;

constexpr double kFrameSeconds = 0.1;
constexpr double kKillAfter = 5;      // `kill` is refused this long after a spawn, s
constexpr double kRespawnAfter = 1;   // the dead may respawn this long after dying, s
constexpr uint8_t kRespawnHold = 14;  // the deathmatch respawn's teleport hold, in 8 ms
constexpr int kSqItemBackEvent = 1;   // the entity event an item that shows again carries
constexpr float kSpawnHealth = 100;
constexpr double kIntermissionHold = 5;  // the intermission's least time before a button leaves, s
// Its most in a deathmatch of bots alone (no person to press a button), s. A match with a person
// in it, single player and coop wait for a button as long as it takes.
constexpr double kIntermissionMost = 20;

inline Q2Server& sq(void* rules) { return *static_cast<Q2Server*>(rules); }

inline int16_t to_short_angle(float degrees) {
  return static_cast<int16_t>(num::to_int32(double(degrees) * (65536.0 / 360.0)));
}

inline sh::Vec3f parse_vec(const std::string& s) {
  sh::Vec3f v;
  if (std::sscanf(s.c_str(), "%f %f %f", &v.x, &v.y, &v.z) != 3) return {};
  return v;
}

inline sh::Vec3f unpack(const int32_t v[3]) {
  return {float(v[0]) * 0.125f, float(v[1]) * 0.125f, float(v[2]) * 0.125f};
}
// The slots the loop's pool keeps (the endpoint and the listen read them by slot).
inline sh::ClientSlot& pool_slot(Q2Server& s, int slot) {
  if (s.sv.clients.size() < size_t(sh::kMaxClients)) s.sv.clients.resize(sh::kMaxClients);
  return s.sv.clients[size_t(slot)];
}

inline bool deathmatch(const Q2Server& s) { return s.cvars.find("deathmatch")->on(); }
inline bool coop(const Q2Server& s) { return !deathmatch(s) && s.cvars.find("coop")->on(); }

// `sv_fps` as a level starts: 10 to 60, taken down to its ten.
inline int level_fps(const Q2Server& s) {
  const con::Cvar* c = s.cvars.find("sv_fps");
  const double v = c != nullptr ? c->number : 10;
  if (!(v >= 10)) return 10;
  return v >= 60 ? 60 : static_cast<int>(v / 10) * 10;
}

void arrival_flash(Q2Server& s, int slot, const char* name);
void mirror_pool(Q2Server& s);
void announce_entry(Q2Server& s, int slot);
std::string info_name(const Q2Server& s, int slot);  // the name in his userinfo, else "someone"
void register_cvars(Q2Server& s);
double nearest_player(const Q2Server& s, sh::Vec3f p, int skip);
const Q2Entity* spawn_spot(Q2Server& s, int slot);
void warmup_kit(Q2Server& s, int slot);
void spawn_player(Q2Server& s, int slot, bool respawn);
int skill(const Q2Server& s);
int removed_bits(const Q2Server& s, const char* setting);
bool weapon_removed(int bits, std::string_view name);
bool match_removed(const Q2Server& s, const SqItem& it);
bool dm_left_out(const Q2Server& s, int item);
bool left_out(const Q2Server& s, int flags);
size_t team_master(const Q2Server& s, const std::string& team);
void show_item(Q2Server& s, size_t i);
bool drop_item(Q2Server& s, size_t i, float reach);
bool gz_trigger_spawned(const Q2Server& s, const Q2Entity& e);
void drop_items(Q2Server& s);
void touch_items(Q2Server& s, int slot);
void item_frame(Q2Server& s);
// `turns_taken`: `sh::Packet::turns_taken`.
void run_command(Q2Server& s, int slot, const sh::MoveCmd& c, int64_t turns_taken = -1);
// Every change of a player's delta angles since the last look, told once (`turn_player`).
void note_turns(Q2Server& s);
void take_packet(Q2Server& s, const sh::Packet& pk);
void start_intermission(Q2Server& s);
void intermission_frame(Q2Server& s);
sh::Vec3f figure_angles(const Q2Server& s, const Q2Player& p);
void view_frame(Q2Server& s, int slot);
void respawn_frame(Q2Server& s);
double next_frame_time(const Q2Server& s);
void fast_frame(Q2Server& s);
void rules_frame(Q2Server& s);
void fill_rows(Q2Server& s);
sh::HullTrace pool_trace(const void* ctx, sh::Vec3f start, sh::Vec3f mins, sh::Vec3f maxs,
                         sh::Vec3f end);
void fill_lists(Q2Server& s);
bool sq_start(void* r, const MapSpec& map, std::string& error);
void set_info(std::vector<std::pair<std::string, std::string>>& info, const std::string& key,
              const std::string& value);
std::string info_name(const Q2Server& s, int slot);
bool one_player(const Q2Server& s);
void sq_connect(void* r, int slot, const std::string& name, bool spectator, bool bot,
                const float* /*parms: a deathmatch body starts from scratch*/);
void sq_drop(void* r, int slot);
sh::RjumpReady sq_rocket_ready(void* r, int slot, sh::MoveCmd& /*cmd*/, std::string& why);
void sq_frame(void* r, const sh::Packet* packets, int count);
CommandResult sq_client_command(void* r, int slot, const std::string& line);
bool sq_console(void* r, const std::string& line);
void sq_user_info(void* r, int slot, const std::string& key, const std::string& value);
bool sq_pause(void* r, int /*slot*/, bool on);
void sq_carry(void* /*r*/);
void sq_destroy(void* r);
void sq_aid(const void* r, int slot, sh::MoveState& state, sh::SpeedJumpRules& air);
std::string sq_save_problem(const void* r);
bool sq_save(const void* r, std::vector<uint8_t>& out, std::string& error, int64_t saved_unix);
std::vector<uint8_t> sq_take_autosave(void* r);
uint32_t sq_last_sequence(const void* r, int slot);
std::string sq_take_cinematic(void* r);
void sq_clock(const void* r, int slot, int64_t& frame, double& age, sh::Vec3f& pushed);
void sq_area_bits(const void* r, const sh::Vec3f& eye, std::vector<uint8_t>& out);

}  // namespace detail::q2_server

}  // namespace shooters_edge::server
