// Quake III Arena's rules as a runner, the parts its files share (q3_server.hpp): the clocks'
// bounds, the runner's own state, and a restart asked by name. Not part of the public API.
//
// ge:summary Quake III Arena's runner: the bounds and helpers q3_server*.cpp share
// ge:keywords q3 q3-server runner-helpers map-restart
// ge:skill shooter classic
// ge:test tests/shooters_edge_q3_server_test.cpp
#pragma once

#include "shooters_edge/q3/server/q3_server.hpp"

#include <algorithm>
#include <string>
#include <string_view>
#include <utility>

#include "brush/map.hpp"
#include "brush/trace.hpp"
#include "shooter/collision_sets.hpp"
#include "shooters_edge/net/protocol.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"
#include "shooters_edge/q3/defs/q3_items.hpp"
#include "shooters_edge/q3/defs/q3_move.hpp"
#include "shooters_edge/q3/defs/q3_trajectory.hpp"
#include "shooters_edge/q3/server/q3_bot_fill.hpp"
#include "shooters_edge/q3/server/q3_brain.hpp"
#include "shooters_edge/q3/server/q3_brush_collide.hpp"
#include "shooters_edge/q3/server/q3_lines.hpp"
#include "shooters_edge/q3/server/q3_mod_host.hpp"
#include "shooters_edge/q3/server/q3_text.hpp"
#include "shooters_edge/q3/server/q3_worn_arms.hpp"
#include "shooters_edge/server/rules_world.hpp"

namespace shooters_edge::server {
namespace con = ge::console;

namespace detail::q3_server {
constexpr uint32_t kEveryone = 0xffffffffu;
// A full push of the shared command's axis, units a second.
constexpr int kFullPush = 400;
// How far a player's own clock may run from the level's, ms: behind it and ahead of it.
constexpr int32_t kClockBehindMs = 1000, kClockAheadMs = 200;
// A map settles for three frames of this length before anyone is let in.
constexpr int32_t kSettleFrames = 3, kSettleMs = 100;
// A view's angle is 16 bits of a turn; a client that takes a turned view sends it back within
// this much of it (a view may reach it in 256ths of a turn).
constexpr int32_t kTurnMask = 65535, kTakenWithin = 256;

inline Q3Server& of(void* r) { return *static_cast<Q3Server*>(r); }

void bind_rules(con::Cvars& c, Q3Settings& set);
void add_settings(Q3Server& s);
void wear_physics(Q3Server& s);
std::string info_text(const ClientInfo& c);
void set_pair(ClientInfo& c, const std::string& key, const std::string& value);
bool seated(const Q3Server& s, int slot);
bool playing(const Q3Server& s, int slot);
void read_hand_settings(Q3Server& s, int slot);
void let_in(Q3Server& s, int slot, bool first_time);
void keep_hand(Q3Hand& hand, const gc::Q3PlayerState& ps, int impulse);
int8_t axis(int units);
std::string setting_text(const Q3Server& s, std::string_view name);
void make_setting(Q3Server& s, const std::vector<std::string_view>& words);
void ask_map(Q3Server& s, std::string_view word, std::string_view name, MapChange change);
bool kick_named(Q3Server& s, std::string_view name);
void drain(Q3Server& s);
void fill_lists(Q3Server& s);
void tell_lists(Q3Server& s);
void fill_rows(Q3Server& s);
void note_turns(Q3Server& s);
void mirror_pool(Q3Server& s);
void after_call(Q3Server& s);
void seat(Q3Server& s, int slot, const std::string& name, bool spectator, bool bot,
          const Q3InfoPairs& info);

// A RESTART ASKED BY NAME (`map_restart [seconds]`): with seconds to wait (5 when none are
// named) the count is told on the warm-up's clock and the frame that passes it makes the
// change; with none, or when matches open with a warm-up of their own, the change is made now.
// One asked while another waits is dropped. True when the change is made.
template <typename Words>
bool ask_restart(Q3Server& s, const Words& words) {
  constexpr int32_t kUsualWaitS = 5;
  if (s.restart_at != 0) return false;
  const int32_t wait_s = words.size() > 1 ? std::max(0, q3_read_int(words[1])) : kUsualWaitS;
  if (wait_s > 0 && !s.game.set.do_warmup) {
    s.restart_at = s.time_ms + wait_s * 1000;
    s.game.config[kQ3CsWarmup] = std::to_string(s.restart_at);
    s.game.config_changed.push_back(kQ3CsWarmup);
    return false;
  }
  s.pending_map = s.map_name;
  s.pending_change = MapChange::restart;
  return true;
}

}  // namespace detail::q3_server

}  // namespace shooters_edge::server
