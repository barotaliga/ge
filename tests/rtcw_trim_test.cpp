// A Wolfenstein recording cut to a stretch of its time (rtcw_trim.cpp), each release's: every frame
// kept shows what it did in the whole one, and what the server had said before still stands.
//
// ge:summary Tests a Wolfenstein recording cut to a stretch: frames as in the whole, words standing
// ge:keywords test rtcw trim cut rtcw_trim trim_ged dm_49 dm_60 scores remapshader delta opening
// ge:skill replay testing
#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "replay/series.hpp"
#include "rtcw_tape.hpp"
#include "shooters_edge/classic/recorded_start.hpp"
#include "shooters_edge/client/demos/demo_convert.hpp"
#include "shooters_edge/client/demos/demo_timeline.hpp"
#include "shooters_edge/client/demos/demo_trim.hpp"
#include "shooters_edge/client/demos/demo_v2.hpp"

namespace cl = shooters_edge::client;
namespace cn = shooters_edge::net;
namespace gc = ge::classic;
namespace g3 = ge::gen3;

namespace {

using Bytes = std::vector<uint8_t>;
constexpr int kTicks = 200;

// Ten seconds of a level, each snapshot a change from the one before it.
template <class R>
Bytes recording(int protocol, size_t players) {
  cn::RtcwGameState<R> game;
  game.strings[0] = "\\mapname\\village1\\protocol\\" + std::to_string(protocol);
  game.strings[players] = "n\\Hans\\t\\1";
  game.strings[players + 1] = "n\\Joe\\t\\2";
  Bytes file;
  int32_t sequence = 0, commands = 0;
  const auto send = [&](auto&& what) {
    Bytes room(cn::kRtcwWireLimits.message_bytes);
    g3::BitWriter w{room};
    w.write_long(0);
    what(w);
    w.write_byte(g3::kSvcEnd);
    cl::rtcw_demo_append(file, ++sequence, {room.data(), w.size()});
  };
  send([&](g3::BitWriter& w) { cn::rtcw_write_game_state<R>(w, game); });
  rtcw_tape::Moment before, now;
  now.player.view_height = 40;
  now.player.stats[gc::kRtcwStatHealth] = 80;
  now.entities.resize(1);
  now.entities[0].number = now.entities[0].client = 1;
  now.entities[0].type = gc::kRtcwTypePlayer;
  const uint8_t areas[1] = {0xfe};
  for (int32_t n = 0; n < kTicks; ++n) {
    before = now;
    const int32_t time = 10000 + n * 50;
    now.player.command_time = time;
    now.player.origin[0] = float(n);
    now.entities[0].pos.base[1] = float(2 * n);
    send([&](g3::BitWriter& w) {
      const auto say = [&](const char* line) { g3::write_server_command(w, ++commands, line); };
      if (n == 10) say("remapShader \"textures/a\" \"textures/b\" \"0\"");
      if (n == 12) say("remapShader \"textures/c\" \"textures/d\" \"0\"");
      if (n == 20) say("scores 2 3 1 0 5 40 1 0 0 0 -1 1 3 50 1 0 0 0 -1");
      if (n == 30) say("remapShader \"textures/a\" \"textures/e\" \"0\"");
      if (n == 40) say(("cs " + std::to_string(players + 1) + " \"n\\Jack\\t\\2\"").c_str());
      if (n == 99) say("scores 2 4 1 0 6 40 1 0 0 0 -1 1 3 50 1 0 0 0 -1");
      const cn::RtcwSnapshotOut<R> to = {time, 0, areas, &now.player, now.entities};
      const cn::RtcwSnapshotOut<R> from = {time - 50, 0, areas, &before.player, before.entities};
      cn::rtcw_write_snapshot<R>(w, to, n == 0 ? nullptr : &from, n == 0 ? 0 : 1, game.baselines);
    });
  }
  cl::rtcw_demo_end(file);
  return file;
}

Bytes cut(const Bytes& whole, int64_t from_ms, int64_t to_ms) {
  Bytes ged, shorter, plain;
  std::string error;
  ge::replay::TrimCut kept;
  CHECK_MSG(cl::pack_demo(whole, ged, error, {}), error);
  CHECK_MSG(cl::trim_ged(ged, from_ms, to_ms, shorter, kept, error), error);
  CHECK(kept.from_ms <= from_ms && kept.to_ms >= to_ms);
  CHECK_MSG(cl::unpack_demo(shorter, plain, error), error);
  return plain;
}

// Every surface swapped, the last word on each.
std::string swapped(const std::string& swaps) {
  std::vector<std::pair<std::string, std::string>> last;
  for (size_t at = 0; at < swaps.size();) {
    const size_t end = std::min(swaps.find('@', at), swaps.size()), is = swaps.find('=', at);
    const std::string from = swaps.substr(at, is - at), to = swaps.substr(is, end - is);
    std::erase_if(last, [&](const auto& s) { return s.first == from; });
    last.emplace_back(from, to);
    at = end + 1;
  }
  std::ranges::sort(last);
  std::string all;
  for (const auto& [from, to] : last) all += from + to + "\n";
  return all;
}

std::string differs(const cl::DemoState& a, const cl::DemoState& b) {
  const cl::RtcwDemoView *v = cl::rtcw_demo_view(a), *w = cl::rtcw_demo_view(b);
  if (v == nullptr || w == nullptr) return "view";
  if (a.map != b.map || a.names != b.names || a.teams != b.teams) return "players' texts";
  if (v->player.origin[0] != w->player.origin[0]) return "eye";
  if (v->entities.size() != w->entities.size()) return "things";
  for (size_t n = 0; n < v->entities.size(); ++n)
    if (v->entities[n].pos.base[1] != w->entities[n].pos.base[1]) return "thing's place";
  if (v->match.rows != w->match.rows || v->match.side_scores != w->match.side_scores)
    return "board";
  if (swapped(v->swaps) != swapped(w->swaps)) return "surfaces";
  return "";
}

void check_cut(const Bytes& whole, int64_t from_ms, int64_t to_ms) {
  const Bytes part = cut(whole, from_ms, to_ms);
  CHECK(part.size() < whole.size());
  cl::Demo a, b;
  std::string error;
  CHECK_MSG(cl::open_demo(whole, a, error) && cl::open_demo(part, b, error), error);
  int compared = 0;
  while (cl::next_frame(b, error) == cl::DemoRead::frame) {
    while (a.state.time < b.state.time)
      if (cl::next_frame(a, error) != cl::DemoRead::frame) break;
    const std::string what = differs(a.state, b.state);
    CHECK_MSG(what.empty(), std::to_string(b.state.time) + " s: the " + what);
    if (!what.empty()) return;
    ++compared;
  }
  CHECK_MSG(error.empty(), error);
  CHECK_MSG(compared >= int((to_ms - from_ms) / 50), std::to_string(compared));
}

}  // namespace

TEST(a_matchs_recording_cut_shows_what_the_whole_one_did) {
  const Bytes whole = recording<cn::RtcwMpRecords>(60, 576);
  for (const auto& [from, to] : {std::pair<int64_t, int64_t>{3300, 6600}, {0, 5000}, {4950, 9950}})
    check_cut(whole, from, to);
}

TEST(a_campaigns_recording_cut_shows_what_the_whole_one_did) {
  check_cut(recording<cn::RtcwSpRecords>(49, 544), 3300, 6600);
}

TEST(a_piece_of_a_recording_says_when_it_began) {
  Bytes whole = recording<cn::RtcwMpRecords>(60, 576);
  ge::classic::mark_game_state_start(whole, 0, "//start 2026-12-30T22:37:33Z\n");
  cl::Demo d;
  std::string error;
  CHECK_MSG(cl::open_demo(cut(whole, 3300, 6600), d, error), error);
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  // Three seconds in.
  CHECK_MSG(d.state.recorded_start == "2026-12-30T22:37:36Z", d.state.recorded_start);
}
