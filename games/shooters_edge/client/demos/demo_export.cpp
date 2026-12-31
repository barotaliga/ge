// Every player's own recording out of a multiview recording (demo_export.hpp).
//
// ge:summary Every player's single-view recording written out of a multiview recording
// ge:keywords export_views export_target export_source every-player
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_export_test.cpp
#include "shooters_edge/client/demos/demo_export.hpp"

#include <algorithm>
#include <array>
#include <cstring>
#include <utility>

#include "shooters_edge/client/demos/demo_convert.hpp"

namespace shooters_edge::client {

namespace {

constexpr int kSlots = 32;

// The format the opened recording converts from: a module's multiview source is kept beside
// the view it opened as.
DemoFormat source_of(const Demo& d) {
  return d.multiview_source.empty() ? d.state.format : DemoFormat::q2_multiview;
}

const char* extension(DemoFormat f) {
  switch (f) {
    case DemoFormat::single:
      return ".dem";
    case DemoFormat::client:
      return ".qwd";
    case DemoFormat::q2:
      return ".dm2";
    default:
      return ".demo";
  }
}

std::string file_letters(const std::string& name) {
  std::string out;
  for (const char c : name) {
    const bool plain = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
    if (plain)
      out += c;
    else if (!out.empty() && out.back() != '_')
      out += '_';  // one mark for a run of other letters, none in front
  }
  while (!out.empty() && out.back() == '_') out.pop_back();
  return out;
}

// One level's recording cut into its players' views, added to `out`.
void level_views(const std::vector<uint8_t>& recording, int level, int pov, DemoFormat from,
                 DemoFormat to, std::vector<ExportedView>& out) {
  Demo d;
  std::string error;
  if (!open_demo(recording, d, error)) return;
  // Who plays, and under what name: read off every frame where the recording says so (the
  // multiplayer protocol's); a module's format names no one here, so each slot is tried.
  std::array<bool, kSlots> plays{};
  std::array<std::string, kSlots> names;
  const bool told = from == DemoFormat::multiview;
  std::string map;
  for (;;) {
    std::string why;
    const DemoRead r = next_frame(d, why);
    if (r != DemoRead::frame) break;  // a recording cut short still gives what it holds
    if (map.empty()) map = d.state.map;
    if (!told) break;
    for (size_t k = 0; k < kSlots && k < d.state.players.size(); k++) {
      // A slot plays when it is in the frame under a name and does not watch.
      if (!d.state.players[k].present || d.state.spectator[k] || d.state.names[k].empty()) continue;
      plays[k] = true;
      names[k] = d.state.names[k];
    }
  }
  for (int k = 0; k < kSlots; k++) {
    const size_t slot = static_cast<size_t>(k);
    if (pov >= 0 ? k != pov : (told && !plays[slot])) continue;
    ConvertOptions options;
    options.pov = k;
    ExportedView view;
    ConvertNotes notes;
    std::string why;
    if (!convert_demo(recording, to, options, view.bytes, notes, why) || notes.frames == 0)
      continue;
    view.player = k;
    view.player_name = names[slot];
    view.map = map;
    view.level = level;
    view.frames = notes.frames;
    view.name = map + "_p" + std::to_string(k) +
                (names[slot].empty() ? std::string() : "_" + file_letters(names[slot])) +
                extension(to);
    out.push_back(std::move(view));
  }
}

void put_u32(std::vector<uint8_t>& b, uint32_t v) {
  for (int i = 0; i < 4; i++) b.push_back(static_cast<uint8_t>(v >> (8 * i)));
}
void put_f32(std::vector<uint8_t>& b, float f) {
  uint32_t u = 0;
  std::memcpy(&u, &f, 4);
  put_u32(b, u);
}
void put_i16(std::vector<uint8_t>& b, int v) {
  b.push_back(static_cast<uint8_t>(v & 0xFF));
  b.push_back(static_cast<uint8_t>((v >> 8) & 0xFF));
}

// One command record as a client writes it: the time, kind 0, the command (msec, three bytes of
// padding, the angles, the moves, buttons, impulse) and the view's angles.
void put_command(std::vector<uint8_t>& b, float time, const ge::replay::PlayerCommand& c) {
  put_f32(b, time);
  b.push_back(0);
  b.push_back(static_cast<uint8_t>(std::min<uint32_t>(c.msec, 255)));
  b.insert(b.end(), 3, 0);
  for (int i = 0; i < 3; i++) put_f32(b, c.view[i]);
  for (int i = 0; i < 3; i++) put_i16(b, static_cast<int>(c.move[i]));
  b.push_back(static_cast<uint8_t>(c.buttons));
  b.push_back(static_cast<uint8_t>(c.select));
  for (int i = 0; i < 3; i++) put_f32(b, c.view[i]);
}

}  // namespace

int64_t with_commands(std::vector<uint8_t>& qwd, std::span<const ge::replay::TimedCommand> track,
                      int player) {
  // The records' starts and times; the commands the conversion made up (moves off the velocity,
  // no buttons) are left out, the player's own go in their place. Refused when one does not read.
  const auto has = [&] {
    for (const ge::replay::TimedCommand& c : track)
      if (static_cast<int>(c.command.player) == player) return true;
    return false;
  };
  if (!has()) return 0;
  struct At {
    size_t from, to;
    float time;
  };
  std::vector<At> records;
  for (size_t at = 0; at < qwd.size();) {
    if (at + 5 > qwd.size()) return 0;
    float t = 0;
    std::memcpy(&t, qwd.data() + at, 4);
    const uint8_t kind = qwd[at + 4];
    size_t end = at + 5;
    if (kind == 1) {
      if (end + 4 > qwd.size()) return 0;
      uint32_t n = 0;
      std::memcpy(&n, qwd.data() + end, 4);
      end += 4 + n;
    } else if (kind == 2) {
      end += 8;
    } else if (kind == 0) {
      end += 36;
    } else {
      return 0;  // no record at all
    }
    if (end > qwd.size()) return 0;
    if (kind != 0) records.push_back({at, end, t});
    at = end;
  }
  std::vector<uint8_t> out;
  out.reserve(qwd.size() + track.size() * 41);
  int64_t put = 0;
  size_t next = 0;
  const auto mine = [&](size_t k) { return static_cast<int>(track[k].command.player) == player; };
  for (const At& r : records) {
    for (; next < track.size() && double(track[next].time_ms) / 1000.0 <= double(r.time); next++)
      if (mine(next))
        put_command(out, float(double(track[next].time_ms) / 1000.0), track[next].command), put++;
    out.insert(out.end(), qwd.begin() + static_cast<std::ptrdiff_t>(r.from),
               qwd.begin() + static_cast<std::ptrdiff_t>(r.to));
  }
  for (; next < track.size(); next++)
    if (mine(next))
      put_command(out, float(double(track[next].time_ms) / 1000.0), track[next].command), put++;
  if (put > 0) qwd = std::move(out);
  return put;
}

bool export_target(DemoFormat from, DemoFormat& to) {
  if (from == DemoFormat::multiview) {
    to = DemoFormat::client;
    return true;
  }
  if (from == DemoFormat::q2_multiview) {
    to = DemoFormat::q2;
    return true;
  }
  return false;
}

bool export_source(const std::vector<uint8_t>& recording, DemoFormat& from, std::string& error) {
  Demo d;
  if (!open_demo(recording, d, error)) return false;
  from = source_of(d);
  return true;
}

bool export_views(const std::vector<uint8_t>& recording, int pov, DemoFormat to,
                  std::vector<ExportedView>& out, std::string& error) {
  out.clear();
  Demo d;
  if (!open_demo(recording, d, error)) return false;
  const DemoFormat from = source_of(d);
  DemoFormat usual{};
  if (!export_target(from, usual)) {
    error = "it holds one player's view only (a " + format_words(from) + ")";
    return false;
  }
  if (!convert_supported(from, to)) {
    error = "a " + format_words(from) + " is not written as a " + format_words(to);
    return false;
  }
  // A recording kept through a map change holds its levels one after another: each level's own
  // bytes start at the first record read after the last frame of the level before it.
  std::vector<size_t> starts;
  int counted = 0;
  for (;;) {
    std::string why;
    const size_t before = d.pos;
    if (next_frame(d, why) != DemoRead::frame) break;
    if (d.state.levels == counted) continue;
    counted = d.state.levels;
    starts.push_back(starts.empty() ? 0 : d.level_from > starts.back() ? d.level_from : before);
  }
  if (starts.size() < 2) {
    level_views(recording, 0, pov, from, to, out);
  } else {
    for (size_t k = 0; k < starts.size(); k++) {
      const size_t end = k + 1 < starts.size() ? starts[k + 1] : d.bytes.size();
      const std::vector<uint8_t> level(d.bytes.begin() + static_cast<long>(starts[k]),
                                       d.bytes.begin() + static_cast<long>(end));
      level_views(level, static_cast<int>(k), pov, from, to, out);
    }
  }
  if (out.empty()) {
    error =
        pov >= 0 ? "player " + std::to_string(pov) + " plays in none of it" : "nobody plays in it";
    return false;
  }
  // The players' own commands off the commands track, where the file has one (the first level's).
  ge::replay::CommandLayout layout;
  std::vector<ge::replay::TimedCommand> track;
  std::string none;
  if (to == DemoFormat::client && ge::replay::stream_commands(recording, layout, track, none))
    for (ExportedView& v : out)
      if (v.level == 0) v.commands = with_commands(v.bytes, track, v.player);
  return true;
}

}  // namespace shooters_edge::client
