// A sample game's view reader for the merge's tests (replay/merge.hpp): a "demo" is a line of
// text naming the level, the player and when he pressed record in the made match
// (replay/sync_trial.hpp); the reader makes the view's replay file and its timeline from it.
//
// ge:summary Test helper: a sample game's demos and its view reader over the made match
// ge:keywords test replay-merge sample view_reader demo made-match
// ge:skill replay testing
#pragma once

#include <cstdint>
#include <cstdio>
#include <span>
#include <string>
#include <vector>

#include "replay/merge.hpp"
#include "replay/stream.hpp"
#include "replay/sync_trial.hpp"

namespace merge_sample {

namespace gr = ge::replay;

// The player's recording of `level`, begun at `start_ms` of the match; `clock`: its packets
// carry the server's time.
inline std::vector<uint8_t> demo(const std::string& level, int player, int64_t start_ms,
                                 bool clock) {
  const std::string text = "SMPDEMO " + level + " " + std::to_string(player) + " " +
                           std::to_string(start_ms) + " " + (clock ? "1" : "0");
  return {text.begin(), text.end()};
}

inline bool mine(std::span<const uint8_t> file) {
  const std::string_view magic = "SMPDEMO ";
  return file.size() > magic.size() &&
         std::string_view(reinterpret_cast<const char*>(file.data()), magic.size()) == magic;
}

// One level's view; a demo whose level is "a+b" holds both, one after the other.
inline void read_one(const std::string& level, int player, long long start, int clock,
                     gr::ReadView& out);

inline bool read(std::span<const uint8_t> file, std::vector<gr::ReadView>& views,
                 std::string& error) {
  const std::string text(file.begin(), file.end());
  char level[32] = {};
  int player = 0, clock = 0;
  long long start = 0;
  if (std::sscanf(text.c_str(), "SMPDEMO %31s %d %lld %d", level, &player, &start, &clock) != 4) {
    error = "not a sample demo";
    return false;
  }
  if (std::string(level) == "broken") {
    error = "the recording ends inside its first frame";
    return false;
  }
  const std::string all(level);
  for (size_t at = 0;;) {
    const size_t plus = all.find('+', at);
    views.emplace_back();
    read_one(all.substr(at, plus == std::string::npos ? plus : plus - at), player, start, clock,
             views.back());
    if (plus == std::string::npos) return true;
    at = plus + 1;
  }
}

inline void read_one(const std::string& level, int player, long long start, int clock,
                     gr::ReadView& out) {
  static const ge::replay::trial::Truth truth = ge::replay::trial::match();
  ge::replay::trial::Recording r;
  r.player = player;
  r.start_ms = start;
  r.clock = clock != 0;
  r.jitter_ms = 30;
  out.level = level;
  out.timeline = ge::replay::trial::view(truth, r);
  gr::StreamHeader h;
  h.game = "sample";
  h.meta = {{"map", level}, {"player", std::to_string(player)}};
  h.tracks = {{1, gr::TrackKind::messages, gr::TrackCodec::stored, "frames"}};
  gr::StreamWriter w;
  gr::stream_begin(w, h, out.ged);
  const std::vector<uint8_t> frame(16, static_cast<uint8_t>(player));
  gr::stream_add(w, 1, 0, frame);
  gr::stream_end_block(w, true);
  gr::stream_finish(w, {{"duration_ms", std::to_string(out.timeline.end_ms)}});
}

inline constexpr gr::ViewReader kReader{mine, read};

}  // namespace merge_sample
