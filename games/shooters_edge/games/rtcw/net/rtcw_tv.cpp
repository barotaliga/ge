// Where a watched player is, and the names in a recorded match (rtcw_tv.hpp).
//
// ge:summary A recorded Return to Castle Wolfenstein match: a player's place, its button names
// ge:keywords rtcw tv broadcast watcher watch-place command-names instantiate rtcwmpendgame
// ge:skill net replay gen3
// ge:test tests/rtcw_tv_test.cpp
#include "shooters_edge/games/rtcw/net/rtcw_tv.hpp"

#include <span>
#include <string>
#include <vector>

#include "gen3/tv_impl.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_move.hpp"

namespace shooters_edge::net {

namespace gc = ge::classic;
namespace g3 = ge::gen3;

namespace {

void place(const void* watch, int slot, server::WatchPlace& out) {
  const auto& players = static_cast<const RtcwTvState*>(watch)->players;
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

}  // namespace

server::WatchPlaceFn rtcw_watch_place() { return place; }

void rtcw_tv_watch_hooks(ge::server::ServerGame& game) {
  g3::tv_watch_hooks<RtcwMpEndGame>(game);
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

// The kit's broadcast code, compiled here once for the match's program.
template void ge::gen3::tv_view(const shooters_edge::net::RtcwTvState&, int, std::vector<uint8_t>&);
template bool ge::gen3::tv_read(shooters_edge::net::RtcwTvState&, std::span<const uint8_t>,
                                std::string&);
template void ge::gen3::tv_write_keyframe(const shooters_edge::net::RtcwTvState&,
                                          std::vector<uint8_t>&);
template void ge::gen3::tv_write_frame(const shooters_edge::net::RtcwTvState&,
                                       const shooters_edge::net::RtcwTvState&,
                                       std::vector<uint8_t>&);
