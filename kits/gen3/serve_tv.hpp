// A SERVED MATCH BROADCAST AND WATCHED BY THE SERVER CORE (engine/server/record.hpp, playback.hpp):
// the match a game serves on serve.hpp taken off its rules as it stands, written as tv.hpp's
// keyframes and frames, so a match is recorded whole and a TV node can carry it; and the core's
// watch hooks over a kept state.
//
// THE BROADCAST: each server frame the match is read (every player in, every entity the server
// shows anyone with who it is for, the level's strings, the lines told since the last frame) and
// written as what changed since the frame before. The core passes many times between two steps of
// the rules (to read the port): those frames are a byte each, so the file holds the match at the
// rate clients are sent it. Nothing is taken or kept until the first keyframe is asked for, so a
// server nobody records pays nothing.
//
// THE WATCH: a kept state started from a keyframe and moved on by each frame. A player's view is
// the same bytes off a kept state and off the live match (`tv_view`), so a recording played back
// is held to the match it was made from.
//
// `S` is the game's served match (serve.hpp's `D`). It is read through the calls it already
// answers: `rules_seats`, `rules_has`, `rules_player` (a player as his client is sent him),
// `rules_entity_count`, `rules_pick` (with `S::kPick`'s flags: to nobody, to one, to all but one),
// and `rules_state(n) const`, the one call this adds: the record read, beside the writable one.
// Nothing here is the game's own: where a watched player stands is (its state's fields).
//
// ge:summary A served match's broadcast taken off the rules, and the server core's watch hooks
// ge:keywords gen3 serve-tv serve-tv-state tv-frame tv-keyframe broadcast server-record watch-hooks
// ge:keywords serve_tv_capture serve_tv_frame serve_tv_keyframe serve_player_view tv_watch_hooks
// ge:skill gen3 net replay
// ge:test tests/gen3_serve_tv_test.cpp
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "gen3/pick.hpp"
#include "gen3/tv.hpp"
#include "server/server.hpp"

namespace ge::gen3 {

template <class G>
struct ServeTv {
  TvState<G> kept;  // the match as the last frame or keyframe wrote it
  TvState<G> now;   // scratch: the match as it stands
  bool on = false;
};

// The match as `serve` holds it now, into `out` (its lines left alone).
template <class S, class G>
void serve_tv_capture(const S& serve, TvState<G>& out) {
  out.server_time = serve.time;
  const std::vector<std::string>& strings = serve.serve_end().game.strings;
  for (size_t i = 0; i < std::min(out.strings.size(), strings.size()); i++)
    if (out.strings[i] != strings[i]) out.strings[i] = strings[i];
  // A player or an entity gone keeps nothing of what it was, so two states of one match hold the
  // same bits.
  const size_t seats =
      serve.running ? std::min(out.players.size(), static_cast<size_t>(serve.rules_seats())) : 0;
  for (size_t n = 0; n < out.players.size(); n++) {
    TvPlayer<G>& to = out.players[n];
    const int slot = static_cast<int>(n);
    if (n < seats && serve.rules_has(slot))
      to = {true, serve.rules_player(slot)};
    else if (to.present)
      to = {};
  }
  // The last number is nobody's.
  const size_t count = serve.running ? std::min(out.entities.size() - 1,
                                                static_cast<size_t>(serve.rules_entity_count()))
                                     : 0;
  constexpr PickFlags kFlags = S::kPick.flags;
  for (size_t i = 0; i < out.entities.size(); i++) {
    TvEntity<G>& to = out.entities[i];
    const int n = static_cast<int>(i);
    const PickEnt e = i < count ? serve.rules_pick(n) : PickEnt{};
    if (!e.linked || (e.flags & kFlags.to_nobody) != 0) {
      if (to.present) to = {};
      continue;
    }
    to.present = true;
    to.state = serve.rules_state(n);
    to.state.number = n;
    to.audience = (e.flags & kFlags.to_one) != 0           ? TvFor::only
                  : (e.flags & kFlags.to_all_but_one) != 0 ? TvFor::all_but
                                                           : TvFor::everyone;
    to.client = to.audience == TvFor::everyone
                    ? uint8_t{0}
                    : static_cast<uint8_t>(e.single_client & (G::kMaxClients - 1));
  }
}

// What changed since the last call, appended to `out`; nothing before the first keyframe.
template <class S, class G>
void serve_tv_frame(ServeTv<G>& tv, S& serve, std::vector<uint8_t>& out) {
  if (!tv.on) return;
  // Between two steps of the rules only the players' moves come in: what a viewer is shown is
  // the match at each step, as a client is sent it, so a pass with no step tells nothing.
  if (serve.running && serve.time == tv.kept.server_time) return tv_write_same(out);
  serve_tv_capture(serve, tv.now);
  tv.now.lines.clear();
  for (const auto& line : serve.told) tv.now.lines.push_back({line.client, line.text});
  serve.told.clear();
  tv_write_frame(tv.kept, tv.now, out);
  std::swap(tv.kept, tv.now);
}

// The match whole, appended to `out`; the first call starts the broadcast.
template <class S, class G>
void serve_tv_keyframe(ServeTv<G>& tv, S& serve, std::vector<uint8_t>& out) {
  if (!tv.on) {
    tv.on = true;
    serve.keep_told = true;
    serve_tv_capture(serve, tv.kept);
  }
  // The state the last frame left: the frames after this keyframe are deltas from it.
  tv_write_keyframe(tv.kept, out);
}

// What `player` is shown in the live match now (`tv_view`).
template <class G, class S>
void serve_player_view(const S& serve, int player, std::vector<uint8_t>& out) {
  TvState<G> now;
  serve_tv_capture(serve, now);
  // Through the stream's own bytes: a minus zero is sent as zero, so only what is read back holds
  // the bits a watcher has.
  std::vector<uint8_t> bytes;
  tv_write_keyframe(now, bytes);
  TvState<G> read;
  std::string error;
  if (tv_read(read, bytes, error)) tv_view(read, player, out);
}

// The core's watch hooks filled in: a kept state per watcher, a player's view off it.
template <class G>
void tv_watch_hooks(ge::server::ServerGame& g) {
  using State = TvState<G>;
  g.watch_open = []() -> void* { return new State; };
  g.watch_close = [](void* w) { delete static_cast<State*>(w); };
  g.watch_keyframe = [](void* w, std::span<const uint8_t> bytes, std::string& error) {
    return tv_read(*static_cast<State*>(w), bytes, error);
  };
  g.watch_frame = g.watch_keyframe;
  g.watch_players = [](const void* w) { return tv_players(*static_cast<const State*>(w)); };
  g.watch_view = [](const void* w, int player, std::vector<uint8_t>& out) {
    tv_view(*static_cast<const State*>(w), player, out);
  };
}

}  // namespace ge::gen3
