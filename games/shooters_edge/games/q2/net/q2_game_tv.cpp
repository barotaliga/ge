// Quake II's game broadcast and watch hooks, defined (q2_game_tv.hpp).
//
// ge:summary Quake II's game broadcast and watch hooks, defined
// ge:keywords tv-frame watch-hooks q2 player-view q2_tv_state
// ge:skill net replay shooter
// ge:test tests/shooters_edge_q2_record_server_test.cpp
#include "shooters_edge/games/q2/net/q2_game_tv.hpp"

#include <array>
#include <cmath>
#include <span>
#include <string>

#include "shooters_edge/games/q2/net/q2_tv_picture.hpp"

namespace shooters_edge::net {

namespace {

namespace sv = shooters_edge::server;

void put16(std::vector<uint8_t>& out, int32_t v) {
  const auto u = static_cast<uint16_t>(v);
  out.push_back(static_cast<uint8_t>(u & 0xFF));
  out.push_back(static_cast<uint8_t>(u >> 8));
}

// Eighths of a unit, and 65536ths of a turn, as shorts (wrapping as the wire's do).
int32_t eighths(float v) { return static_cast<int32_t>(std::lround(static_cast<double>(v) * 8)); }
int32_t turn16(float deg) {
  return static_cast<int32_t>(std::lround(static_cast<double>(deg) * 65536.0 / 360.0));
}

// The bytes of one view from the front of `bytes`; 0 when it does not read.
constexpr size_t kViewBytes = 1 + 6 + 6 + 1 + 2 + 1 + 2 + 1 + 2 + 2 + 1 + 1 + 1 + 64;
size_t view_size(std::span<const uint8_t> bytes) {
  if (bytes.empty()) return 0;
  if (bytes[0] == 0) return 1;
  return bytes[0] == 1 && bytes.size() >= kViewBytes ? kViewBytes : 0;
}

struct Watch {
  std::array<std::vector<uint8_t>, kQ2ViewSlots> views;
};

bool keep(Watch& w, std::span<const uint8_t> bytes, std::string& error) {
  std::span<const uint8_t> match;  // for the game's window: a watcher reads the states
  size_t at = 0;
  if (!q2_tv_picture(bytes, match, at)) {
    error = "Quake II's frame ends inside the match's stream";
    return false;
  }
  for (int k = 0; k < kQ2ViewSlots; k++) {
    const size_t n = view_size(bytes.subspan(at));
    if (n == 0) {
      error = "Quake II's frame does not read at slot " + std::to_string(k) + " (byte " +
              std::to_string(at) + " of " + std::to_string(bytes.size()) + ")";
      return false;
    }
    w.views[static_cast<size_t>(k)].assign(bytes.begin() + static_cast<std::ptrdiff_t>(at),
                                           bytes.begin() + static_cast<std::ptrdiff_t>(at + n));
    at += n;
  }
  if (at != bytes.size()) {
    error = "Quake II's frame has " + std::to_string(bytes.size() - at) + " bytes past its slots";
    return false;
  }
  return true;
}

void* watch_open() { return new Watch(); }
void watch_close(void* w) { delete static_cast<Watch*>(w); }
bool watch_frame(void* w, std::span<const uint8_t> bytes, std::string& error) {
  return keep(*static_cast<Watch*>(w), bytes, error);
}
int watch_players(const void*) { return kQ2ViewSlots; }
void watch_view(const void* w, int player, std::vector<uint8_t>& out) {
  const Watch& watch = *static_cast<const Watch*>(w);
  if (player < 0 || player >= kQ2ViewSlots || watch.views[static_cast<size_t>(player)].empty())
    out.assign(1, 0);
  else
    out = watch.views[static_cast<size_t>(player)];
}

int16_t short_at(const std::vector<uint8_t>& v, size_t at) {
  return static_cast<int16_t>(static_cast<uint16_t>(v[at] | (v[at + 1] << 8)));
}

// A slot's place off its view's bytes: origin in eighths at 1, view angles at 7, health at 20.
void watch_place(const void* w, int slot, shooters_edge::server::WatchPlace& out) {
  const Watch& watch = *static_cast<const Watch*>(w);
  if (slot < 0 || slot >= kQ2ViewSlots) return;
  const std::vector<uint8_t>& v = watch.views[static_cast<size_t>(slot)];
  if (v.size() < kViewBytes || v[0] != 1) return;
  out.in = true;
  out.origin = {short_at(v, 1) / 8.0f, short_at(v, 3) / 8.0f, short_at(v, 5) / 8.0f};
  out.pitch = static_cast<float>(short_at(v, 7)) * (360.0f / 65536.0f);
  out.yaw = static_cast<float>(short_at(v, 9)) * (360.0f / 65536.0f);
  out.alive = short_at(v, 20) > 0;
}

}  // namespace

shooters_edge::server::WatchPlaceFn q2_watch_place() { return watch_place; }

void q2_player_view(const sv::RulesCommon& c, int slot, std::vector<uint8_t>& out) {
  const sv::RulesWorld& world = c.world;
  if (slot < 0 || slot >= kQ2ViewSlots || slot >= world.max_clients ||
      static_cast<size_t>(slot) + 1 >= world.entities.size() || !world.clients[slot].active ||
      world.clients[slot].spectator) {
    out.push_back(0);
    return;
  }
  const sv::WorldEntity& e = world.entities[static_cast<size_t>(slot) + 1];
  const sv::PlayerNumbers& n = world.clients[slot].numbers;
  out.push_back(1);
  for (int i = 0; i < 3; i++) put16(out, eighths(e.origin[i]));
  for (int i = 0; i < 3; i++) put16(out, turn16(e.view_angles[i]));
  out.push_back(static_cast<uint8_t>(e.modelindex));
  put16(out, e.frame);
  out.push_back(static_cast<uint8_t>(e.skin));
  put16(out, e.effects);
  out.push_back(static_cast<uint8_t>(e.carried_model));
  put16(out, static_cast<int32_t>(n.health));
  put16(out, static_cast<int32_t>(n.frags));
  out.push_back(static_cast<uint8_t>(n.weapon_model));
  out.push_back(static_cast<uint8_t>(static_cast<int32_t>(n.weapon_frame)));
  out.push_back(static_cast<uint8_t>(e.waterlevel));
  for (const int16_t s : n.stats) put16(out, s);
}

void q2_tv_state(const sv::RulesCommon& c, std::vector<uint8_t>& out) {
  for (int k = 0; k < kQ2ViewSlots; k++) q2_player_view(c, k, out);
}

namespace {

// The stream gone on to the rules' newest frame: its blocks in `out` (none between two of the
// rules' frames). A level's first, or the first after a pause in the asking, is a game state.
void stream_on(Q2Tv& tv, const sv::RulesCommon& c, const Q2TvSource& from,
               std::vector<uint8_t>& out) {
  const int32_t level = from.wire->server_count;
  const bool follows =
      tv.have && tv.level == level && (from.frame == tv.frame || from.frame == tv.frame + 1);
  if (follows && from.frame == tv.frame) return;
  tv.frame = from.frame;
  if (follows) {
    sv::Mvd2Frame now;
    sv::q2_mvd2_frame(c, *from.wire, from.capture, tv.live, now);
    sv::mvd2_write_frame(out, tv.last, now);
    tv.last = std::move(now);
    return;
  }
  tv.have = true;
  tv.level = level;
  sv::q2_mvd2_level(c, *from.wire, from.capture, tv.live, tv.start);
  tv.last = tv.start.base;
  sv::mvd2_write_level(out, tv.start);
}

}  // namespace

void q2_tv_frame_out(Q2Tv& tv, const sv::RulesCommon& c, const Q2TvSource& from,
                     std::vector<uint8_t>& out) {
  if (from.wire != nullptr) {
    std::vector<uint8_t> blocks;
    stream_on(tv, c, from, blocks);
    q2_put_tv_picture(out, blocks);
  }
  q2_tv_state(c, out);
}

void q2_tv_keyframe_out(Q2Tv& tv, const sv::RulesCommon& c, const Q2TvSource& from,
                        std::vector<uint8_t>& out) {
  if (from.wire != nullptr) {
    std::vector<uint8_t> blocks;
    stream_on(tv, c, from, blocks);  // its frame was asked for first: nothing to do
    // The game state as it stands, so the blocks after it change what it holds.
    sv::Mvd2Level level = tv.start;
    level.config_strings = tv.live.sent;
    level.base = tv.last;
    blocks.clear();
    sv::mvd2_write_magic(blocks);
    sv::mvd2_write_level(blocks, level);
    q2_put_tv_picture(out, blocks);
  }
  q2_tv_state(c, out);
}

void q2_watch_hooks(ge::server::ServerGame& g) {
  g.watch_open = watch_open;
  g.watch_close = watch_close;
  g.watch_keyframe = watch_frame;  // a frame is whole: a keyframe is the same bytes
  g.watch_frame = watch_frame;
  g.watch_players = watch_players;
  g.watch_view = watch_view;
}

}  // namespace shooters_edge::net
