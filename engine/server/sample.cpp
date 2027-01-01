// The sample game, defined.
//
// ge:summary The server core's sample game: create, frame, hash
// ge:keywords server sample-game walkers
// ge:skill net
// ge:test tests/server_core_test.cpp
#include "server/sample.hpp"

#include <cstdio>
#include <string>
#include <vector>

#include "core/prng.hpp"
#include "core/size.hpp"
#include "net/packet.hpp"

namespace ge::server {

namespace {

constexpr int32_t kRing = 1000;

struct Sample {
  core::Rng rng{1};
  std::vector<int32_t> at;
  std::vector<int8_t> moved;  // each bot's last step: -1, 0 or 1
  int64_t frames = 0;
  std::string goal;  // the rule `goal` as set ("": unset); changes no step
};

uint64_t ring_hash(int64_t frames, const std::vector<int32_t>& at) {
  uint64_t h = 1469598103934665603ull ^ static_cast<uint64_t>(frames);
  for (int32_t a : at) h = (h ^ static_cast<uint32_t>(a)) * 1099511628211ull;
  return h;
}

void put_u(std::vector<uint8_t>& o, uint64_t v) {
  while (v >= 0x80) {
    o.push_back(static_cast<uint8_t>(v | 0x80));
    v >>= 7;
  }
  o.push_back(static_cast<uint8_t>(v));
}

bool get_u(std::span<const uint8_t> b, size_t& at, uint64_t& v) {
  v = 0;
  for (int shift = 0; shift < 64 && at < b.size(); shift += 7) {
    const uint8_t c = b[at++];
    v |= static_cast<uint64_t>(c & 0x7F) << shift;
    if ((c & 0x80) == 0) return true;
  }
  return false;
}

// What bot `player` sees: its own cell, then every other bot within kSight cells either way round
// the ring, as (its number, its offset folded to unsigned), in number order.
constexpr int32_t kSight = 12;

void view_of(const std::vector<int32_t>& at, int player, std::vector<uint8_t>& out) {
  if (player < 0 || static_cast<size_t>(player) >= at.size()) return;
  const int32_t me = at[static_cast<size_t>(player)];
  put_u(out, static_cast<uint32_t>(me));
  for (size_t i = 0; i < at.size(); i++) {
    if (static_cast<int>(i) == player) continue;
    int32_t d = (at[i] - me + kRing) % kRing;
    if (d > kRing / 2) d -= kRing;
    if (d < -kSight || d > kSight) continue;
    put_u(out, i);
    put_u(out, static_cast<uint32_t>(d < 0 ? -2 * d - 1 : 2 * d));
  }
}

void* create(const ServerConfig& c, std::string& error) {
  if (c.map != "ring") {
    error = "the sample game has one map, 'ring', not '" + c.map + "'";
    return nullptr;
  }
  auto* s = new Sample;
  s->rng = core::make_rng(c.seed);
  s->at.resize(static_cast<size_t>(c.bots));
  for (int32_t& a : s->at) a = core::int_in(s->rng, 0, kRing - 1);
  if (const auto goal = c.created.find("goal"); goal != c.created.end()) s->goal = goal->second;
  return s;
}

void destroy(void* g) { delete static_cast<Sample*>(g); }

double frame_seconds(const void*) { return 1.0 / 60.0; }

void frame(void* g) {
  auto* s = static_cast<Sample*>(g);
  s->moved.resize(s->at.size());
  for (size_t i = 0; i < s->at.size(); i++) {
    const int32_t step = core::int_in(s->rng, -1, 1);
    s->moved[i] = static_cast<int8_t>(step);
    s->at[i] = (s->at[i] + step + kRing) % kRing;
  }
  s->frames++;
}

int seated(const void* g) { return static_cast<int>(static_cast<const Sample*>(g)->at.size()); }

uint64_t hash(const void* g) {
  const auto* s = static_cast<const Sample*>(g);
  return ring_hash(s->frames, s->at);
}

void tv_frame(const void* g, std::vector<uint8_t>& out) {
  const auto* s = static_cast<const Sample*>(g);
  for (size_t i = 0; i < s->moved.size(); i += 4) {
    uint8_t b = 0;
    for (size_t k = 0; k < 4 && i + k < s->moved.size(); k++)
      b |= static_cast<uint8_t>((s->moved[i + k] + 1) << (2 * k));
    out.push_back(b);
  }
}

// Each walker's step of the last frame as a player's command: `left` or `right` held, the move to
// the right, the view turned to its cell round the ring.
void tv_commands(const void* g, std::vector<replay::PlayerCommand>& out) {
  const auto* s = static_cast<const Sample*>(g);
  for (size_t i = 0; i < s->moved.size(); i++) {
    replay::PlayerCommand c;
    c.player = static_cast<uint32_t>(i);
    c.msec = 17;
    c.buttons = s->moved[i] < 0 ? 1u : s->moved[i] > 0 ? 2u : 0u;
    c.move[1] = static_cast<float>(s->moved[i]);
    c.view[1] = static_cast<float>(s->at[i]) * (360.0f / static_cast<float>(kRing));
    out.push_back(c);
  }
}

void tv_keyframe(const void* g, std::vector<uint8_t>& out) {
  const auto* s = static_cast<const Sample*>(g);
  put_u(out, static_cast<uint64_t>(s->frames));
  put_u(out, s->at.size());
  for (int32_t a : s->at) put_u(out, static_cast<uint32_t>(a));
}

// Its public status: a walker per bot, scored by its cell, in the mode "walk".
void fill_status(const void* g, net::Status& st) {
  const auto* s = static_cast<const Sample*>(g);
  st.mode = "walk";
  for (size_t i = 0; i < s->at.size(); i++) {
    net::StatusPlayer p;
    p.name = "walker" + std::to_string(i + 1);
    p.score = s->at[i];
    p.minutes = static_cast<uint16_t>(s->frames / 3600);
    p.flags = net::kPlayerBot;
    st.players.push_back(p);
  }
  st.keys.push_back({"frames", std::to_string(s->frames)});
  if (!s->goal.empty()) st.keys.push_back({"goal", s->goal});
}

// Its one console word, the rule `goal <cell>`: taken with a number, anything else is not its.
bool console_line(void* g, const std::string& line) {
  const std::string word = "goal ";
  if (line.compare(0, word.size(), word) != 0) return false;
  std::string value = line.substr(word.size());
  if (value.size() >= 2 && value.front() == '"' && value.back() == '"')
    value = value.substr(1, value.size() - 2);
  if (value.empty() || value.find_first_not_of("0123456789") != std::string::npos) return false;
  static_cast<Sample*>(g)->goal = value;
  return true;
}

std::string status(const void* g) {
  const auto* s = static_cast<const Sample*>(g);
  char out[48];
  std::snprintf(out, sizeof out, "first=%d", s->at.empty() ? -1 : s->at[0]);
  return s->goal.empty() ? std::string(out) : std::string(out) + " goal=" + s->goal;
}

void player_view(const void* g, int player, std::vector<uint8_t>& out) {
  view_of(static_cast<const Sample*>(g)->at, player, out);
}

void* watch_open() { return new SampleWatch; }
void watch_close(void* w) { delete static_cast<SampleWatch*>(w); }
bool watch_keyframe(void* w, std::span<const uint8_t> bytes, std::string& error) {
  auto* sw = static_cast<SampleWatch*>(w);
  const bool ok = sample_watch_keyframe(*sw, bytes);
  if (!ok) error = sw->error;
  return ok;
}
bool watch_frame(void* w, std::span<const uint8_t> bytes, std::string& error) {
  auto* sw = static_cast<SampleWatch*>(w);
  const bool ok = sample_watch_frame(*sw, bytes);
  if (!ok) error = sw->error;
  return ok;
}
int watch_players(const void* w) {
  return static_cast<int>(static_cast<const SampleWatch*>(w)->at.size());
}
void watch_view(const void* w, int player, std::vector<uint8_t>& out) {
  view_of(static_cast<const SampleWatch*>(w)->at, player, out);
}

ServerGame make() {
  ServerGame g;
  g.binary = "sample_server";
  g.title = "the sample game";
  g.protocol = net::protocol_id("server_sample", 1);
  g.default_port = 27600;
  g.discovery_port = 27610;
  g.max_clients = 16;
  g.default_map = "ring";
  g.create = create;
  g.destroy = destroy;
  g.frame_seconds = frame_seconds;
  g.frame = frame;
  g.seated = seated;
  g.hash = hash;
  g.status = status;
  g.fill_status = fill_status;
  g.console = console_line;
  g.version = 1;
  // Its players join over the engine's own protocol, which needs no words of the game's.
  static const SleepTalk talk{.protocol = g.protocol};
  static const ScaleEntry entry{g.base_dir, g.title, g.default_port, "", &talk};
  g.scale_games = &entry;
  g.scale_count = 1;
  g.tv_frame = tv_frame;
  g.tv_keyframe = tv_keyframe;
  g.tv_commands = tv_commands;
  g.command_buttons = "left right";
  g.command_move = "cells a frame: forward, right, up";
  g.watch_open = watch_open;
  g.watch_close = watch_close;
  g.watch_keyframe = watch_keyframe;
  g.watch_frame = watch_frame;
  g.watch_players = watch_players;
  g.watch_view = watch_view;
  g.player_view = player_view;
  return g;
}

}  // namespace

const ServerGame& sample_game() {
  static const ServerGame g = make();
  return g;
}

bool sample_watch_keyframe(SampleWatch& w, std::span<const uint8_t> bytes) {
  size_t at = 0;
  uint64_t frames = 0, count = 0;
  if (!get_u(bytes, at, frames) || !get_u(bytes, at, count) || count > bytes.size()) {
    w.error = "a keyframe's head is damaged";
    return false;
  }
  std::vector<int32_t> ring(core::to_size(count));
  for (int32_t& a : ring) {
    uint64_t v = 0;
    if (!get_u(bytes, at, v) || v >= kRing) {
      w.error = "a keyframe's cells are damaged";
      return false;
    }
    a = static_cast<int32_t>(v);
  }
  w.frames = static_cast<int64_t>(frames);
  w.at = std::move(ring);
  w.started = true;
  return true;
}

bool sample_watch_frame(SampleWatch& w, std::span<const uint8_t> bytes) {
  if (!w.started) return true;  // before its first keyframe a viewer has nothing to move
  if (bytes.size() != (w.at.size() + 3) / 4) {
    w.error = "a frame of " + std::to_string(bytes.size()) + " bytes for " +
              std::to_string(w.at.size()) + " bots";
    return false;
  }
  for (size_t i = 0; i < w.at.size(); i++) {
    const int step = ((bytes[i / 4] >> (2 * (i % 4))) & 3) - 1;
    w.at[i] = (w.at[i] + step + kRing) % kRing;
  }
  w.frames++;
  return true;
}

uint64_t sample_watch_hash(const SampleWatch& w) { return ring_hash(w.frames, w.at); }

}  // namespace ge::server
