// The served Quake III Arena match's broadcast and watch hooks (q3_serve_tv.hpp).
//
// ge:summary The served Quake III Arena match taken off the rules, written as frames, watched
// ge:keywords q3 tv capture frame keyframe watch hooks serve
// ge:skill net replay
#include "shooters_edge/games/q3/net/q3_serve_tv.hpp"

namespace shooters_edge::net {

namespace {

namespace sv = shooters_edge::server;
namespace gc = ge::classic;

// A slot's place off the kept match: the player's own state, velocity included; a spectator is
// not in, a dead player (or one held still) not alive.
void watch_place(const void* w, int slot, sv::WatchPlace& out) {
  const Q3TvState& m = *static_cast<const Q3TvState*>(w);
  if (slot < 0 || slot >= static_cast<int>(m.players.size())) return;
  const Q3TvPlayer& p = m.players[static_cast<size_t>(slot)];
  if (!p.present) return;
  const gc::Q3PlayerState& ps = p.state;
  out.in = ps.move_type != gc::kQ3MoveSpectator && ps.move_type != gc::kQ3MoveNoclip;
  out.alive = out.in && ps.move_type == gc::kQ3MoveNormal && ps.stats[gc::kQ3StatHealth] > 0;
  out.origin = {ps.origin[0], ps.origin[1], ps.origin[2]};
  out.velocity = {ps.velocity[0], ps.velocity[1], ps.velocity[2]};
  out.has_velocity = true;
  out.pitch = ps.view_angles[0];
  out.yaw = ps.view_angles[1];
}

}  // namespace

sv::WatchPlaceFn q3_watch_place() { return watch_place; }

void q3_tv_capture(const Q3Serve& serve, Q3TvState& out) { ge::gen3::serve_tv_capture(serve, out); }
void q3_serve_tv_frame(Q3ServeTv& tv, Q3Serve& serve, std::vector<uint8_t>& out) {
  ge::gen3::serve_tv_frame(tv, serve, out);
}
void q3_serve_tv_keyframe(Q3ServeTv& tv, Q3Serve& serve, std::vector<uint8_t>& out) {
  ge::gen3::serve_tv_keyframe(tv, serve, out);
}
void q3_serve_player_view(const Q3Serve& serve, int player, std::vector<uint8_t>& out) {
  ge::gen3::serve_player_view<Q3TvGame>(serve, player, out);
}
void q3_watch_hooks(ge::server::ServerGame& g) { ge::gen3::tv_watch_hooks<Q3TvGame>(g); }

}  // namespace shooters_edge::net
