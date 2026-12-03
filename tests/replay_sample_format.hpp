// A sample game's demo writer for the export's tests (replay/export.hpp): replay files of the
// game "sample" whose header meta lists the levels ("maps": a,b) and the players ("players":
// a,b; an empty name is a player with none), written as a line of text a demo, so a test reads
// what the export asked the game for.
//
// ge:summary Test helper: a sample game's replay files and its demo writer for export tests
// ge:keywords test replay-export sample demo_format sample_ged sample_format
// ge:skill replay testing
#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "replay/export.hpp"
#include "replay/series.hpp"
#include "replay/stream.hpp"

namespace sample {

namespace gr = ge::replay;

inline std::vector<std::string> split(const std::string& s) {
  std::vector<std::string> v;
  if (s.empty()) return v;
  size_t at = 0;
  for (;;) {
    const size_t c = s.find(',', at);
    v.push_back(s.substr(at, c == std::string::npos ? c : c - at));
    if (c == std::string::npos) return v;
    at = c + 1;
  }
}

// A replay file of `game` whose levels play `maps` with `players` in each.
inline std::vector<uint8_t> ged(const std::string& maps, const std::string& players,
                                const std::string& game = "sample") {
  gr::StreamHeader h;
  h.game = game;
  h.meta = {{"maps", maps}, {"players", players}};
  h.tracks = {{1, gr::TrackKind::messages, gr::TrackCodec::stored, "frames"}};
  std::vector<uint8_t> out;
  gr::StreamWriter w;
  gr::stream_begin(w, h, out);
  const std::vector<uint8_t> frame(16, 7);
  gr::stream_add(w, 1, 0, frame);
  gr::stream_end_block(w, true);
  gr::stream_finish(w, {{"duration_ms", "1000"}});
  return out;
}

inline bool header(std::span<const uint8_t> b, gr::StreamHeader& h, std::string& error) {
  gr::StreamReader r;
  if (!gr::read_stream_header(b, r, error)) return false;
  h = r.header;
  return true;
}

inline bool mine(std::span<const uint8_t> b) {
  gr::StreamHeader h;
  std::string e;
  return header(b, h, e) && h.game == "sample";
}

inline bool extensions(std::span<const uint8_t>, std::vector<std::string>& out, std::string&) {
  out = {"smp", "solo"};
  return true;
}

inline bool levels(std::span<const uint8_t> b, std::vector<gr::ExportLevel>& out,
                   std::string& error) {
  gr::StreamHeader h;
  if (!header(b, h, error)) return false;
  // Each level's clock restarts, as some games' do.
  for (const std::string& m : split(gr::meta_get(h.meta, "maps"))) out.push_back({m, 0});
  if (out.empty()) error = "the file names no map";
  return !out.empty();
}

inline bool players(std::span<const uint8_t> b, int, std::vector<gr::ExportPlayer>& out,
                    std::string& error) {
  gr::StreamHeader h;
  if (!header(b, h, error)) return false;
  int32_t id = 0;
  for (const std::string& p : split(gr::meta_get(h.meta, "players"))) out.push_back({id++, p});
  return true;
}

inline bool write(std::span<const uint8_t> b, int level, int32_t player, std::string_view ext,
                  gr::ExportedDemo& out, std::string& error) {
  std::vector<gr::ExportLevel> l;
  if (!levels(b, l, error)) return false;
  if (l[static_cast<size_t>(level)].map == "broken") {
    error = "the level's first frame is damaged";
    return false;
  }
  const std::string text = l[static_cast<size_t>(level)].map + " level " + std::to_string(level) +
                           " player " + std::to_string(player) + " as " + std::string(ext);
  out.bytes.assign(text.begin(), text.end());
  if (ext == "solo") out.approximated.push_back("3 other players' names are not kept");
  return true;
}

inline constexpr gr::DemoFormat kFormat{mine, extensions, levels, players, write};

}  // namespace sample
