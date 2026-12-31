// Where a watched player is, and the names in a recorded match (rtcw_tv.hpp).
//
// ge:summary A recorded Return to Castle Wolfenstein match: a player's place, its button names
// ge:keywords rtcw tv broadcast watcher watch-place command-names instantiate rtcwmpendgame
// ge:skill net replay gen3
// ge:test tests/rtcw_tv_test.cpp
#include "shooters_edge/games/rtcw/net/rtcw_tv.hpp"

#include <span>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "gen3/oob.hpp"
#include "gen3/tv_impl.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"

namespace shooters_edge::net {

namespace gc = ge::classic;
namespace g3 = ge::gen3;

namespace {

template <class State>
void place_in(const State& watch, int slot, server::WatchPlace& out) {
  const auto& players = watch.players;
  if (slot < 0 || slot >= kRtcwMaxClients || !players[size_t(slot)].present) return;
  const gc::RtcwPlayerState& ps = players[size_t(slot)].state;
  // The fallen who wait for their side's next wave are in the match and have no body.
  const bool waits = (ps.move_flags & gc::kRtcwFlagLimbo) != 0;
  const bool body = ps.move_type == gc::kRtcwMoveNormal || ps.move_type == gc::kRtcwMoveDead;
  out.in = body || waits;
  out.alive = ps.move_type == gc::kRtcwMoveNormal && !waits && ps.stats[gc::kRtcwStatHealth] > 0;
  out.origin = {ps.origin[0], ps.origin[1], ps.origin[2]};
  out.velocity = {ps.velocity[0], ps.velocity[1], ps.velocity[2]};
  out.has_velocity = true;
  out.pitch = ps.view_angles[0];
  out.yaw = ps.view_angles[1];
}

void place(const void* watch, int slot, server::WatchPlace& out) {
  std::visit([&](const auto& m) { place_in(m, slot, out); },
             *static_cast<const RtcwWatched*>(watch));
}

bool read_on(void* w, std::span<const uint8_t> bytes, std::string& error) {
  return std::visit([&](auto& m) { return g3::tv_read(m, bytes, error); },
                    *static_cast<RtcwWatched*>(w));
}

}  // namespace

server::WatchPlaceFn rtcw_watch_place() { return place; }

std::optional<RtcwRelease> rtcw_told_release(std::span<const uint8_t> keyframe) {
  // Read as the match's: the texts are whole by the time the two differ.
  static_assert(g3::kConfigStringsOf<RtcwMpEndGame::Records> ==
                g3::kConfigStringsOf<RtcwSpEndGame::Records>);
  RtcwTvState told;
  std::string ignored;
  (void)g3::tv_read(told, keyframe, ignored);
  const int protocol =
      g3::packet_number(g3::packet_info_value(told.strings[g3::kCsServerInfo], "protocol"));
  for (const RtcwRelease r : {RtcwRelease::kMulti, RtcwRelease::kSingle})
    if (protocol == gc::rtcw_protocol(r)) return r;
  return std::nullopt;
}

void rtcw_tv_watch_hooks(ge::server::ServerGame& game) {
  game.watch_open = []() -> void* { return new RtcwWatched; };
  game.watch_close = [](void* w) { delete static_cast<RtcwWatched*>(w); };
  game.watch_keyframe = [](void* w, std::span<const uint8_t> bytes, std::string& error) {
    RtcwWatched& watched = *static_cast<RtcwWatched*>(w);
    if (rtcw_told_release(bytes) == RtcwRelease::kSingle)
      watched.emplace<RtcwSpTvState>();
    else
      watched.emplace<RtcwTvState>();
    return read_on(w, bytes, error);
  };
  game.watch_frame = read_on;
  game.watch_players = [](const void* w) {
    return std::visit([](const auto& m) { return g3::tv_players(m); },
                      *static_cast<const RtcwWatched*>(w));
  };
  game.watch_view = [](const void* w, int player, std::vector<uint8_t>& out) {
    std::visit([&](const auto& m) { g3::tv_view(m, player, out); },
               *static_cast<const RtcwWatched*>(w));
  };
  // The command's eight buttons, then its eight weapon buttons (rtcw_serve.cpp keeps them so).
  game.command_buttons =
      "attack talk use_holdable gesture walking sprint activate any attack2 zoom quick_grenade "
      "reload lean_left lean_right drop";
  game.command_move = "a 127th of full speed: forward, right, up (up jumps, down crouches)";
  game.command_weapons =
      "knife luger mp40 mauser fg42 grenade panzerfaust venom flamethrower tesla speargun knife2 "
      "colt thompson garand bar pineapple rocket_launcher sniper_rifle snooper_scope venom_full "
      "speargun_co2 fg42_scope bar2 sten medic_syringe ammo artillery silencer akimbo cross "
      "dynamite dynamite2 prox monster_attack1 monster_attack2 monster_attack3 smoke_trail "
      "gauntlet sniper mortar very_big_explosion medkit pliers smoke_grenade "
      "binoculars";
}

}  // namespace shooters_edge::net

// The kit's broadcast code, compiled here once for each release.
#define RTCW_BROADCAST(State)                                                                    \
  template void ge::gen3::tv_view(const shooters_edge::net::State&, int, std::vector<uint8_t>&); \
  template bool ge::gen3::tv_read(shooters_edge::net::State&, std::span<const uint8_t>,          \
                                  std::string&);                                                 \
  template void ge::gen3::tv_write_keyframe(const shooters_edge::net::State&,                    \
                                            std::vector<uint8_t>&);                              \
  template void ge::gen3::tv_write_frame(const shooters_edge::net::State&,                       \
                                         const shooters_edge::net::State&, std::vector<uint8_t>&);
RTCW_BROADCAST(RtcwTvState)
RTCW_BROADCAST(RtcwSpTvState)
#undef RTCW_BROADCAST
