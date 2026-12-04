// Every player's own recording out of a multiview recording (demo_export.hpp).
//
// ge:summary Every player's single-view recording written out of a multiview recording
// ge:keywords export_views export_target export_source every-player
// ge:skill shooter replay
// ge:test tests/shooters_edge_demo_export_test.cpp
#include "shooters_edge/client/demo_export.hpp"

#include <array>
#include <utility>

#include "shooters_edge/client/demo_convert.hpp"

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

}  // namespace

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
  return true;
}

}  // namespace shooters_edge::client
