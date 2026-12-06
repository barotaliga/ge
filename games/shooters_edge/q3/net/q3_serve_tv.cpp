// The served Quake III Arena match's broadcast and watch hooks (q3_serve_tv.hpp).
//
// ge:summary The served Quake III Arena match taken off the rules, written as frames, watched
// ge:keywords q3 tv capture frame keyframe watch hooks serve
// ge:skill net replay
#include "shooters_edge/q3/net/q3_serve_tv.hpp"

#include <string>

namespace shooters_edge::net {

namespace {

namespace sv = shooters_edge::server;
namespace gc = ge::classic;

void* watch_open() { return new Q3TvState; }
void watch_close(void* w) { delete static_cast<Q3TvState*>(w); }
bool watch_read(void* w, std::span<const uint8_t> bytes, std::string& error) {
  return q3_tv_read(*static_cast<Q3TvState*>(w), bytes, error);
}
int watch_players(const void* w) { return q3_tv_players(*static_cast<const Q3TvState*>(w)); }
void watch_view(const void* w, int player, std::vector<uint8_t>& out) {
  q3_tv_view(*static_cast<const Q3TvState*>(w), player, out);
}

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

void q3_tv_capture(const Q3Serve& serve, Q3TvState& out) {
  out.server_time = serve.time;
  const std::vector<std::string>& strings = serve.host.end.game.strings;
  for (size_t i = 0; i < out.strings.size() && i < strings.size(); i++)
    if (out.strings[i] != strings[i]) out.strings[i] = strings[i];
  for (Q3TvPlayer& p : out.players) p.present = false;
  for (Q3TvEntity& e : out.entities) e.present = false;
  if (!serve.running || !serve.game) return;
  const sv::Q3Game& g = *serve.game;
  for (int n = 0; n < g.set.max_clients && n < int(out.players.size()); n++) {
    const sv::Q3Client& c = g.clients[n];
    if (c.pers.connected == sv::Q3Connected::no) continue;
    out.players[size_t(n)] = {true, c.ps};
  }
  for (int n = 0; n < g.level.entity_count && n < kQ3MaxEntities - 1; n++) {
    const sv::Q3Ent& e = g.ents[n];
    const int32_t flags = e.r.sv_flags;
    if (!e.r.linked || (flags & sv::kQ3SvNoClient)) continue;
    Q3TvEntity& to = out.entities[size_t(n)];
    to.present = true;
    to.state = e.s;
    to.state.number = n;
    const bool only = (flags & sv::kQ3SvSingleClient) != 0;
    const bool all_but = (flags & sv::kQ3SvNotSingleClient) != 0;
    to.audience = only ? Q3TvFor::only : all_but ? Q3TvFor::all_but : Q3TvFor::everyone;
    to.client = only || all_but ? uint8_t(e.r.single_client & (gc::kQ3MaxClients - 1)) : uint8_t{0};
  }
  // An entity gone keeps nothing of what it was, so two states of one match hold the same bits.
  for (Q3TvPlayer& p : out.players)
    if (!p.present) p = Q3TvPlayer{};
  for (Q3TvEntity& e : out.entities)
    if (!e.present) e = Q3TvEntity{};
}

void q3_serve_tv_frame(Q3ServeTv& tv, Q3Serve& serve, std::vector<uint8_t>& out) {
  if (!tv.on) return;
  // Between two steps of the rules only the players' moves come in: what a viewer is shown is
  // the match at each step, as a client is sent it, so a pass with no step tells nothing.
  if (serve.running && serve.time == tv.kept.server_time) return q3_tv_write_same(out);
  q3_tv_capture(serve, tv.now);
  tv.now.lines.clear();
  for (const sv::Q3ClientText& line : serve.told) tv.now.lines.push_back({line.client, line.text});
  serve.told.clear();
  q3_tv_write_frame(tv.kept, tv.now, out);
  std::swap(tv.kept, tv.now);
}

void q3_serve_tv_keyframe(Q3ServeTv& tv, Q3Serve& serve, std::vector<uint8_t>& out) {
  if (!tv.on) {
    tv.on = true;
    serve.keep_told = true;
    q3_tv_capture(serve, tv.kept);
  }
  // The state the last frame left: the frames after this keyframe are deltas from it.
  q3_tv_write_keyframe(tv.kept, out);
}

void q3_serve_player_view(const Q3Serve& serve, int player, std::vector<uint8_t>& out) {
  Q3TvState now;
  q3_tv_capture(serve, now);
  q3_tv_view(now, player, out);
}

void q3_watch_hooks(ge::server::ServerGame& g) {
  g.watch_open = watch_open;
  g.watch_close = watch_close;
  g.watch_keyframe = watch_read;
  g.watch_frame = watch_read;
  g.watch_players = watch_players;
  g.watch_view = watch_view;
}

}  // namespace shooters_edge::net
