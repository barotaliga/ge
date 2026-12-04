// One view's recording read into a timeline (demo_timeline.hpp).
//
// ge:summary One view's recording read into a timeline of clock marks, events and players' paths
// ge:keywords demo_timelines print_key player-path
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_timeline_test.cpp
#include "shooters_edge/client/demo_timeline.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <utility>

#include "shooters_edge/client/demo_convert.hpp"

namespace shooters_edge::client {

namespace {

constexpr int kSlots = 32;

int64_t to_ms(double seconds) { return static_cast<int64_t>(std::llround(seconds * 1000.0)); }

// The level being read: its timeline and each slot's path while it is read.
struct Level {
  size_t from = 0;  // where the level's bytes start in the recording
  ViewMarks line;
  double began = 0;  // the demo's clock at the level's first frame
  std::array<TimelinePath, kSlots> by_slot;
  std::array<int32_t, kSlots> frags{};  // as last told, a client recording's
};

void stand(Level& l, int slot, int64_t at, const ge::shooter::Vec3f& where) {
  if (slot < 0 || slot >= kSlots) return;
  l.by_slot[static_cast<size_t>(slot)].points.push_back({at, where.x, where.y, where.z});
}

}  // namespace

uint64_t print_key(std::string_view text) {
  while (!text.empty() && (text.back() == '\n' || text.back() == '\r' || text.back() == ' '))
    text.remove_suffix(1);
  uint64_t h = 1469598103934665603ull;
  for (const char c : text) {
    h ^= static_cast<uint8_t>(c) & 0x7fu;
    h *= 1099511628211ull;
  }
  return h;
}

uint64_t frags_key(int player, int count) {
  return print_key("\x01frags " + std::to_string(player) + " " + std::to_string(count));
}

bool demo_timelines(std::vector<uint8_t> recording, std::vector<ViewMarks>& out,
                    std::string& error) {
  out.clear();
  Demo d;
  if (!open_demo(std::move(recording), d, error)) return false;
  const DemoFormat kind = d.state.format;
  if (!d.multiview_source.empty() || d.eyes_source != nullptr || kind == DemoFormat::multiview ||
      kind == DemoFormat::q2_multiview) {
    error = "it is not one player's own recording";
    return false;
  }
  Level level;
  int levels_read = 0;
  bool open = false;
  // Where each kept level's bytes start and end: a level starts at the first record read after
  // the last frame of the level before it.
  std::vector<std::pair<size_t, size_t>> cuts;
  size_t level_from = 0;
  int levels_counted = d.state.levels;
  const auto close = [&](size_t to) {
    if (open) {
      for (int k = 0; k < kSlots; k++) {
        TimelinePath& path = level.by_slot[static_cast<size_t>(k)];
        if (path.points.empty()) continue;
        path.player = k;
        level.line.paths.push_back(std::move(path));
      }
      if (!level.line.paths.empty()) {
        out.push_back(std::move(level.line));
        cuts.emplace_back(level.from, to);
      }
    }
    open = false;
  };
  for (;;) {
    std::string why;
    const size_t before = d.pos;
    if (next_frame(d, why) != DemoRead::frame) break;
    const DemoState& s = d.state;
    if (s.levels != levels_counted) {
      levels_counted = s.levels;
      level_from = before;
    }
    if (s.map.empty()) continue;
    if (!open || s.levels != levels_read) {
      close(level_from);
      level = Level();
      level.from = level_from;
      levels_read = s.levels;
      open = true;
      level.began = s.time;
      level.line.format = s.format;
      level.line.map = s.map;
    }
    const bool single = s.format == DemoFormat::single;
    // A game module's recording stamps every frame with the server's clock and holds its own
    // player's state apart from the entities: the clock places it, its own path goes along.
    const bool module = s.format == DemoFormat::q2 || s.format == DemoFormat::q3;
    // A later level's opening block states no time: the clock still reads the level before, and
    // the level's own first time, below it, is where the level begins.
    if (level.line.end_ms == 0 && s.time < level.began) level.began = s.time;
    const int64_t at = to_ms(s.time - level.began);
    if (at < level.line.end_ms) continue;  // a clock that stepped back: the frame is left out
    level.line.end_ms = at;
    level.line.player = single ? s.view_entity - 1 : s.player;
    // A single-player demo's clock is the server's own.
    if (single || module) level.line.clock.push_back({at, to_ms(s.time)});
    if (s.format == DemoFormat::q3) level.line.step = 1.0f;
    for (const DemoPrint& p : s.prints)
      if (!p.text.empty()) level.line.events.push_back({at, print_key(p.text)});
    // A count the level starts with (0, or a late joiner's catch-up) is no happening.
    if (single) {
      for (const auto& [slot, count] : s.frags_set)
        if (count != 0 && at > 0) level.line.events.push_back({at, frags_key(slot, count)});
    } else {
      for (int k = 0; k < kSlots; k++) {
        const size_t slot = static_cast<size_t>(k);
        if (s.frags[slot] == level.frags[slot]) continue;
        level.frags[slot] = s.frags[slot];
        if (s.frags[slot] != 0 && at > 0)
          level.line.events.push_back({at, frags_key(k, s.frags[slot])});
      }
    }
    if (module) {
      const size_t me = static_cast<size_t>(s.player);
      if (s.player >= 0 && s.player < kSlots && me < s.players.size())
        stand(level, s.player, at, s.players[me].origin);
      // And everyone else it saw this frame, where it saw them.
      for (size_t k = 0; k < s.players.size() && k < kSlots; k++)
        if (k != me && s.players[k].present && !s.spectator[k])
          stand(level, static_cast<int>(k), at, s.players[k].origin);
    } else if (single) {
      for (int n = 1; n <= s.max_clients && static_cast<size_t>(n) < s.entities.size(); n++)
        if (s.entities[static_cast<size_t>(n)].present)
          stand(level, n - 1, at, s.entities[static_cast<size_t>(n)].origin);
    } else {
      for (size_t k = 0; k < s.players.size() && k < kSlots; k++)
        if (s.players[k].present && !s.spectator[k])
          stand(level, static_cast<int>(k), at, s.players[k].origin);
    }
  }
  close(d.bytes.size());
  if (out.empty()) {
    error = "it holds no frame with a player in it";
    return false;
  }
  if (out.size() > 1) {
    // A single-player demo opens with a line of text (its music track) before its first block:
    // each later level's cut is given the same line.
    size_t head = 0;
    if (kind == DemoFormat::single) {
      const auto line_end = std::find(d.bytes.begin(), d.bytes.end(), uint8_t{'\n'});
      if (line_end != d.bytes.end()) head = static_cast<size_t>(line_end - d.bytes.begin()) + 1;
    }
    for (size_t k = 0; k < out.size(); k++) {
      const auto [from, to] = cuts[k];
      if (from >= to || to > d.bytes.size()) continue;
      std::vector<uint8_t>& alone = out[k].alone;
      if (from >= head) alone.assign(d.bytes.begin(), d.bytes.begin() + static_cast<long>(head));
      alone.insert(alone.end(), d.bytes.begin() + static_cast<long>(from),
                   d.bytes.begin() + static_cast<long>(to));
    }
  }
  return true;
}

}  // namespace shooters_edge::client
