// A match read off its server, told as frames, and watched again (rtcw_tv.hpp).
//
// ge:summary A Return to Castle Wolfenstein match read off its server for the broadcast, and back
// ge:keywords rtcw tv broadcast capture audience watcher instantiate rtcwmpendgame
// ge:skill net replay gen3
// ge:test tests/rtcw_tv_test.cpp
#include "shooters_edge/rtcw/net/rtcw_tv.hpp"

#include <algorithm>
#include <span>
#include <string>
#include <utility>

#include "gen3/tv_impl.hpp"
#include "shooters_edge/rtcw/defs/rtcw_move.hpp"

namespace shooters_edge::net {

namespace gc = ge::classic;
namespace g3 = ge::gen3;
using Seen = g3::TvEntity<RtcwMpEndGame>;

namespace {

// Whom an entity is told with, by the flags the pick goes by.
void set_audience(const g3::PickEnt& e, Seen& to) {
  constexpr g3::PickFlags kFlags = RtcwMpServe::kPick.flags;
  if ((e.flags & kFlags.to_one) != 0)
    to.audience = g3::TvFor::only;
  else if ((e.flags & kFlags.to_all_but_one) != 0)
    to.audience = g3::TvFor::all_but;
  else
    return;
  to.client = uint8_t(std::clamp(e.single_client, 0, kRtcwMaxClients - 1));
}

const RtcwTvState& kept(const void* watch) { return *static_cast<const RtcwTvState*>(watch); }

bool take(void* watch, std::span<const uint8_t> bytes, std::string& error) {
  return g3::tv_read(*static_cast<RtcwTvState*>(watch), bytes, error);
}

void place(const void* watch, int slot, server::WatchPlace& out) {
  if (slot < 0 || slot >= kRtcwMaxClients || !kept(watch).players[size_t(slot)].present) return;
  const gc::RtcwPlayerState& ps = kept(watch).players[size_t(slot)].state;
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

void rtcw_tv_look(RtcwMpServe& serve, RtcwTvState& out) {
  // From nothing each time: a player or thing gone leaves none of its bits behind.
  std::ranges::fill(out.players, g3::TvPlayer<RtcwMpEndGame>{});
  std::ranges::fill(out.entities, Seen{});
  out.lines.clear();
  out.server_time = serve.time;
  out.strings = serve.serve_end().game.strings;
  out.strings.resize(g3::kConfigStringsOf<RtcwMpRecords>);
  if (!serve.running) return;
  const int seats = std::min(serve.rules_seats(), kRtcwMaxClients);
  for (int slot = 0; slot < seats; ++slot)
    if (serve.rules_has(slot)) out.players[size_t(slot)] = {true, serve.rules_player(slot)};
  // The last number is the wire's word for the end of a list.
  const int most = std::min(serve.rules_entity_count(), int(out.entities.size()) - 1);
  for (int n = 0; n < most; ++n) {
    const g3::PickEnt e = serve.rules_pick(n);
    if (!e.linked || (e.flags & RtcwMpServe::kPick.flags.to_nobody) != 0) continue;
    Seen& to = out.entities[size_t(n)];
    to = {.present = true, .state = serve.rules_state(n)};
    to.state.number = n;
    set_audience(e, to);
  }
}

void rtcw_tv_frame(RtcwTv& tv, RtcwMpServe& serve, std::vector<uint8_t>& out) {
  if (!tv.on) return;
  const bool stepped = !serve.running || serve.time != tv.told.server_time;
  if (!stepped) {
    g3::tv_write_same(out);
    return;
  }
  rtcw_tv_look(serve, tv.next);
  for (server::RtcwClientText& line : std::exchange(serve.told, {}))
    tv.next.lines.push_back({line.client, std::move(line.text)});
  g3::tv_write_frame(tv.told, tv.next, out);
  std::swap(tv.told, tv.next);
}

void rtcw_tv_keyframe(RtcwTv& tv, RtcwMpServe& serve, std::vector<uint8_t>& out) {
  if (!std::exchange(tv.on, true)) {
    serve.keep_told = true;
    rtcw_tv_look(serve, tv.told);
  }
  // As the last frame left it: the frames that follow go on from there.
  g3::tv_write_keyframe(tv.told, out);
}

void rtcw_tv_player_view(RtcwMpServe& serve, int player, std::vector<uint8_t>& out) {
  RtcwTvState now, given;
  rtcw_tv_look(serve, now);
  // Through the stream and back: it has one zero where a number may be a minus zero.
  std::vector<uint8_t> whole;
  std::string error;
  g3::tv_write_keyframe(now, whole);
  if (g3::tv_read(given, whole, error)) g3::tv_view(given, player, out);
}

server::WatchPlaceFn rtcw_watch_place() { return place; }

void rtcw_tv_watch_hooks(ge::server::ServerGame& game) {
  game.watch_open = []() -> void* { return new RtcwTvState; };
  game.watch_close = [](void* watch) { delete static_cast<RtcwTvState*>(watch); };
  game.watch_keyframe = game.watch_frame = take;
  game.watch_players = [](const void* watch) { return g3::tv_players(kept(watch)); };
  game.watch_view = [](const void* watch, int player, std::vector<uint8_t>& out) {
    g3::tv_view(kept(watch), player, out);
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

// The kit's broadcast code, compiled here once for the match's program.
template void ge::gen3::tv_view(const shooters_edge::net::RtcwTvState&, int, std::vector<uint8_t>&);
template bool ge::gen3::tv_read(shooters_edge::net::RtcwTvState&, std::span<const uint8_t>,
                                std::string&);
template void ge::gen3::tv_write_keyframe(const shooters_edge::net::RtcwTvState&,
                                          std::vector<uint8_t>&);
template void ge::gen3::tv_write_frame(const shooters_edge::net::RtcwTvState&,
                                       const shooters_edge::net::RtcwTvState&,
                                       std::vector<uint8_t>&);
