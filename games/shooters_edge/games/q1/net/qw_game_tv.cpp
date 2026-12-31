// The QuakeWorld game's broadcast and watch hooks, defined (qw_game_tv.hpp).
//
// ge:summary The QuakeWorld game's broadcast and watch hooks, defined
// ge:keywords tv-frame tv-keyframe watch-hooks multiview catch-up player-view
// ge:skill net replay shooter
// ge:test tests/shooters_edge_qw_record_server_test.cpp
#include "shooters_edge/games/q1/net/qw_game_tv.hpp"

#include <algorithm>
#include <span>
#include <string>

#include "shooters_edge/games/q1/net/qw_endpoint_cfg.hpp"
#include "shooters_edge/games/q1/net/qw_server.hpp"

namespace shooters_edge::net {

namespace {

// Every whole record of `bytes` applied to the kept match. False with `error` when one is not.
bool keep(MvState& m, std::span<const uint8_t> bytes, std::string& error) {
  size_t at = 0;
  while (at < bytes.size()) {
    MvRecord h;
    const MvSplit split = mv_record(bytes.subspan(at), h);
    if (split != MvSplit::ok) {
      error = "a multiview record at byte " + std::to_string(at) + " of " +
              std::to_string(bytes.size()) +
              (split == MvSplit::more ? " is cut short" : " is damaged");
      return false;
    }
    mv_apply(m, bytes.subspan(at, h.whole));
    at += h.whole;
  }
  return true;
}

void* watch_open() { return new MvState(); }
void watch_close(void* w) { delete static_cast<MvState*>(w); }

bool watch_keyframe(void* w, std::span<const uint8_t> bytes, std::string& error) {
  MvState& m = *static_cast<MvState*>(w);
  m = MvState{};
  return keep(m, bytes, error);
}

bool watch_frame(void* w, std::span<const uint8_t> bytes, std::string& error) {
  return keep(*static_cast<MvState*>(w), bytes, error);
}

int watch_players(const void*) { return 32; }

void watch_view(const void* w, int player, std::vector<uint8_t>& out) {
  mv_player_view(*static_cast<const MvState*>(w), player, out);
}

void watch_place(const void* w, int slot, shooters_edge::server::WatchPlace& out) {
  const MvState& m = *static_cast<const MvState*>(w);
  if (slot < 0 || slot >= 32 || m.broken) return;
  const MvPlayer& p = m.players[slot];
  out.in = p.frame >= 0 && p.frame == m.frames;
  out.alive = out.in && !p.dead && !p.gib && m.stats[slot][0] > 0;
  out.origin = p.origin;
  out.pitch = p.angles.x;
  out.yaw = p.angles.y;
}

}  // namespace

shooters_edge::server::WatchPlaceFn qw_watch_place() { return watch_place; }

uint32_t qw_weapon_number(float weapon_bit) {
  // The axe, then the guns' bits one each from the lowest up.
  constexpr int32_t kBits[8] = {4096, 1, 2, 4, 8, 16, 32, 64};
  const auto bit = static_cast<int32_t>(weapon_bit);
  for (uint32_t k = 0; k < 8; ++k)
    if (bit == kBits[k]) return k + 1;
  return 0;
}

void qw_tv_commands(QwServer& s, std::vector<ge::replay::PlayerCommand>& out) {
  if (s.game == nullptr) return;
  const size_t first = out.size();
  shooters_edge::server::ran_commands(s.game->sv, out);
  int shooter_cmd[sh::kMaxClients];
  std::fill(std::begin(shooter_cmd), std::end(shooter_cmd), -1);
  for (size_t i = first; i < out.size(); ++i) {
    ge::replay::PlayerCommand& c = out[i];
    if (c.player >= static_cast<uint32_t>(sh::kMaxClients)) continue;
    c.weapon = qw_weapon_number(s.game->world.clients[c.player].numbers.weapon);
    // The shot rides the last command holding attack, else the last.
    const int prev = shooter_cmd[c.player];
    if (prev < 0 || (c.buttons & 1u) != 0 || (out[static_cast<size_t>(prev)].buttons & 1u) == 0)
      shooter_cmd[c.player] = static_cast<int>(i);
  }
  for (int slot = 0; slot < sh::kMaxClients; ++slot) {
    const float refire = s.game->world.clients[slot].numbers.attack_finished;
    const bool shot = refire > s.tv_refire[slot];
    s.tv_refire[slot] = refire;
    // A rise with attack held is a shot (a respawn moves the refire end too, attack up).
    if (shot && shooter_cmd[slot] >= 0) {
      ge::replay::PlayerCommand& c = out[static_cast<size_t>(shooter_cmd[slot])];
      if ((c.buttons & 1u) != 0) c.fired = c.weapon;
    }
  }
}

void qw_tv_frame(QwTv& tv, QwServer& s, std::vector<uint8_t>& out) {
  (void)s;
  if (!tv.on || tv.rec.bytes.empty()) return;
  std::string error;
  keep(tv.kept, tv.rec.bytes, error);  // the recorder writes whole records only
  out.insert(out.end(), tv.rec.bytes.begin(), tv.rec.bytes.end());
  tv.rec.bytes.clear();
}

void qw_tv_keyframe(QwTv& tv, QwServer& s, std::vector<uint8_t>& out) {
  if (!tv.on && s.game != nullptr) {
    mvd_start(tv.rec, false, 0);
    tv.rec.stream = true;
    s.streams.push_back(&tv.rec);
    tv.on = true;
    // The level and every player now, so the first keyframe is a whole match too.
    mvd_frame(s, tv.rec);
    std::string error;
    keep(tv.kept, tv.rec.bytes, error);
    tv.rec.bytes.clear();
  }
  const std::vector<uint8_t> catch_up = mv_catch_up(tv.kept);
  out.insert(out.end(), catch_up.begin(), catch_up.end());
}

void qw_tv_stop(QwTv& tv, QwServer& s) {
  if (!tv.on) return;
  std::erase(s.streams, &tv.rec);
  tv.on = false;
}

void qw_watch_hooks(ge::server::ServerGame& g) {
  g.watch_open = watch_open;
  g.watch_close = watch_close;
  g.watch_keyframe = watch_keyframe;
  g.watch_frame = watch_frame;
  g.watch_players = watch_players;
  g.watch_view = watch_view;
  g.recorded = qw_recorded;  // a finished match's recording: sv_hotspots (qw_endpoint_cfg.hpp)
}

}  // namespace shooters_edge::net
