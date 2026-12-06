// A client recording's commands as samples, a track's samples as the net's rows (demo_rows.hpp).
//
// voice: agent (training rows are read by the bots lab and its tools: their errors land in the
// lab's report, never in front of a player)
//
// ge:summary demo_row_tracks' one pass over a client recording; rows_of_track's goals and views
// ge:keywords demo rows training-rows demo_row_tracks rows_of_track gerows segment goal
// ge:skill shooterbots replay bots
// ge:test tests/shooters_edge_demo_rows_test.cpp
#include "shooters_edge/client/demo_rows.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <map>

namespace shooters_edge::client {

namespace {

namespace sh = ge::shooter;
namespace sb = ge::shooterbots;

// `to - from` in degrees, the short way round (-180..180].
float turn(float from, float to) {
  float d = to - from;
  while (d > 180) d -= 360;
  while (d <= -180) d += 360;
  return d;
}

int sign_of(int v) { return v > 0 ? 1 : v < 0 ? -1 : 0; }

void put_u32(std::vector<uint8_t>& b, uint32_t v) {
  for (int i = 0; i < 4; ++i) b.push_back(static_cast<uint8_t>(v >> (8 * i)));
}

// A server info key's value, any case of its name ("" when absent); `has` says whether it was.
std::string info(const DemoState& s, std::string_view key, bool* has = nullptr) {
  for (const auto& [k, v] : s.serverinfo) {
    if (k.size() != key.size()) continue;
    bool same = true;
    for (size_t i = 0; i < k.size() && same; ++i) same = (k[i] | 0x20) == (key[i] | 0x20);
    if (same) {
      if (has != nullptr) *has = true;
      return v;
    }
  }
  if (has != nullptr) *has = false;
  return {};
}

// `N min left` read as N (false for any other status).
bool minutes_left(const std::string& status, int& n) {
  const char* p = status.c_str();
  char* end = nullptr;
  const long v = std::strtol(p, &end, 10);
  if (end == p || std::string_view(end).substr(0, 9) != " min left") return false;
  n = static_cast<int>(v);
  return true;
}

}  // namespace

sb::NetMatch match_of(const DemoState& s, int slot, MatchClock& clock) {
  sb::NetMatch m;
  if (clock.level_t < 0) clock.level_t = s.time;
  const bool teams = std::atoi(info(s, "teamplay").c_str()) != 0;
  // Each side's players and score: a team's name, or each player alone.
  std::map<std::string, std::pair<int, int>> sides;  // side -> (players, score)
  std::string mine;
  const size_t n = std::min(s.names.size(), s.frags.size());
  for (size_t i = 0; i < n; ++i) {
    if (s.names[i].empty() || (i < s.spectator.size() && s.spectator[i])) continue;
    const std::string side = teams ? "t:" + s.teams[i] : "p:" + std::to_string(i);
    auto& [players, score] = sides[side];
    players++;
    score += s.frags[i];
    if (static_cast<int>(i) == slot) mine = side;
  }
  int most = 0, players = 0;
  for (const auto& [side, v] : sides) {
    most = std::max(most, v.first);
    players += v.first;
  }
  if (teams && sides.size() >= 2)
    m.mode = most <= 1 ? sb::NetMode::duel : most == 2 ? sb::NetMode::two : sb::NetMode::four;
  else if (!teams && players >= 2)
    m.mode = players == 2 ? sb::NetMode::duel : sb::NetMode::ffa;
  if (!mine.empty() && sides.size() >= 2) {
    int best = 0;
    bool any = false;
    for (const auto& [side, v] : sides)
      if (side != mine && (!any || v.second > best)) {
        best = v.second;
        any = true;
      }
    m.scored = true;
    m.lead = sides[mine].second - best;
    // His own place among every player: how many have more frags, and the best other's.
    const int own = s.frags[static_cast<size_t>(slot)];
    int top = 0;
    bool other = false;
    for (size_t i = 0; i < n; ++i) {
      if (s.names[i].empty() || (i < s.spectator.size() && s.spectator[i])) continue;
      m.players++;
      if (static_cast<int>(i) == slot) continue;
      if (s.frags[i] > own) m.rank++;
      if (!other || s.frags[i] > top) top = s.frags[i];
      other = true;
    }
    m.own_lead = own - top;
  }
  // The clock.
  const double limit = 60.0 * std::atof(info(s, "timelimit").c_str());
  bool has_status = false;
  const std::string status = info(s, "status", &has_status);
  int left_min = 0;
  if (has_status) {
    if (minutes_left(status, left_min)) {
      // First seen running: it began N minutes short of the limit (a minute's change just now).
      if (clock.start < 0) clock.start = s.time - std::max(0.0, limit - 60.0 * left_min);
    } else {
      clock.start = -1;  // before the match (or after it)
    }
    clock.status = status;
  } else if (clock.start < 0) {
    clock.start = clock.level_t;
  }
  if (limit > 0 && clock.start >= 0) m.left_s = std::max(0.0, limit - (s.time - clock.start));
  return m;
}

bool demo_row_tracks(const Demo& opened, RowRead& out, std::string& error) {
  out = {};
  if (opened.state.format != DemoFormat::client) {
    error =
        "training rows are read off a client recording (it alone keeps the player's "
        "commands), and this is another format; next: name the multiplayer client's own "
        "recording of a game";
    return false;
  }
  Demo d = opened;
  int levels = -1;
  bool have_frame = false, have_cmd = false, cut = true;
  MatchClock clock;
  sb::NetMatch match;
  sh::Vec3f origin, velocity, last_angles;
  double frame_t = 0;
  for (;;) {
    const DemoRead r = next_frame(d, error);
    if (r == DemoRead::error) return false;
    if (r == DemoRead::end) break;
    const DemoState& s = d.state;
    ++out.frames;
    out.seconds = s.time;
    if (s.levels != levels) {
      levels = s.levels;
      out.tracks.push_back({});
      out.tracks.back().map = s.map;
      have_frame = false;
      have_cmd = false;
      cut = true;
      clock = {};
    }
    RowTrack& track = out.tracks.back();
    if (track.map.empty()) track.map = s.map;
    const size_t slot = static_cast<size_t>(s.player);
    if (slot < s.names.size() && !s.names[slot].empty()) out.player = s.names[slot];
    const bool own = slot < s.players.size() && s.players[slot].present;
    const sh::Vec3f now = own ? s.players[slot].origin : s.eye - sh::Vec3f{0, 0, s.view_height};
    const bool playing = !s.intermission && !s.following && !d.recorder_watches && !s.paused &&
                         s.velocity_read && s.stats[kStatHealth] > 0 && !s.map.empty() &&
                         (slot >= s.spectator.size() || !s.spectator[slot]);
    // The commands of this frame were sent on what the frame before showed.
    for (const DemoCmd& c : s.commands) {
      ++out.commands;
      if (have_frame && have_cmd && playing && c.msec > 0) {
        if (cut) {
          ++track.segments;
          cut = false;
        }
        RowSample m;
        m.t = c.time;
        m.origin = origin;
        m.velocity = velocity;
        m.pitch = last_angles.x;
        m.yaw = last_angles.y;
        const float dt = static_cast<float>(c.msec) * 0.001f;
        m.action.forward = sign_of(c.forward);
        m.action.side = sign_of(c.side);
        m.action.attack = (c.buttons & 1) != 0;
        m.action.jump = (c.buttons & 2) != 0;
        m.action.yaw_rate = turn(last_angles.y, c.angles.y) / dt;
        m.action.pitch_rate = turn(last_angles.x, c.angles.x) / dt;
        m.match = match;
        m.segment = track.segments - 1;
        track.samples.push_back(m);
      }
      last_angles = c.angles;
      have_cmd = true;
    }
    match = match_of(s, s.player, clock);
    if (!playing) {
      cut = true;
      have_frame = false;
      continue;
    }
    if (have_frame && (sh::length(now - origin) >= kRowTeleport || s.time - frame_t > kRowGapS))
      cut = true;
    origin = now;
    velocity = s.velocity;
    frame_t = s.time;
    have_frame = true;
  }
  return true;
}

void rows_of_track(const sh::MoveWorld& world, const RowTrack& track, RowSet& out) {
  const std::vector<RowSample>& v = track.samples;
  size_t begin = 0;
  while (begin < v.size()) {
    size_t end = begin;
    while (end < v.size() && v[end].segment == v[begin].segment) ++end;
    if (v[end - 1].t - v[begin].t >= kRowLeastS) {
      size_t near = begin, far = begin, soon = begin;  // each only ever moves on
      for (size_t i = begin; i < end; ++i) {
        while (soon + 1 < end && v[soon].t < v[i].t + sb::kNetTurnS) ++soon;
        const sb::NetAction& held = v[i].action;
        const sh::Vec3f flat{v[i].velocity.x, v[i].velocity.y, 0};
        if (held.forward == 0 && held.side == 0 && !held.jump && sh::length(flat) < kRowIdleSpeed)
          continue;
        near = std::max(near, i);
        far = std::max(far, i);
        while (near + 1 < end && sh::length(v[near].origin - v[i].origin) < sb::kNetGoalNear)
          ++near;
        while (far + 1 < end && sh::length(v[far].origin - v[i].origin) < sb::kNetGoalFar) ++far;
        sb::NetSelf self;
        self.origin = v[i].origin;
        self.velocity = v[i].velocity;
        self.yaw = v[i].yaw;
        self.pitch = v[i].pitch;
        self.goal_near = v[near].origin;
        self.goal_far = v[far].origin;
        self.match = v[i].match;
        const size_t at = out.views.size();
        out.views.resize(at + static_cast<size_t>(sb::kNetInputs));
        sb::net_view(world, self, std::span<float>(out.views).subspan(at));
        // The turn is read over the next `kNetTurnS`, not one command: a mouse moves in bursts,
        // and a single command's turn is mostly none.
        sb::NetAction action = v[i].action;
        if (soon > i && v[soon].t > v[i].t) {
          const float span = static_cast<float>(v[soon].t - v[i].t);
          action.yaw_rate = turn(v[i].yaw, v[soon].yaw) / span;
          action.pitch_rate = turn(v[i].pitch, v[soon].pitch) / span;
        }
        const sb::NetLabels l = sb::net_labels(action);
        for (int pick : l.pick) out.picks.push_back(static_cast<uint8_t>(pick));
      }
    }
    begin = end;
  }
}

std::vector<uint8_t> rows_header() {
  std::vector<uint8_t> b = {'G', 'E', 'R', 'O', 'W', 'S', '1', 0};
  put_u32(b, sb::kNetViewVersion);
  put_u32(b, static_cast<uint32_t>(sb::kNetInputs));
  put_u32(b, static_cast<uint32_t>(sb::kNetHeads));
  for (int size : sb::kNetHeadSizes) put_u32(b, static_cast<uint32_t>(size));
  return b;
}

void append_rows(const RowSet& rows, std::vector<uint8_t>& file) {
  const size_t in = static_cast<size_t>(sb::kNetInputs), heads = static_cast<size_t>(sb::kNetHeads);
  const size_t n = static_cast<size_t>(rows.rows());
  file.reserve(file.size() + n * (4 * in + heads));
  for (size_t r = 0; r < n; ++r) {
    for (size_t i = 0; i < in; ++i) {
      uint32_t bits = 0;
      std::memcpy(&bits, &rows.views[r * in + i], 4);
      put_u32(file, bits);
    }
    for (size_t h = 0; h < heads; ++h) file.push_back(rows.picks[r * heads + h]);
  }
}

}  // namespace shooters_edge::client
