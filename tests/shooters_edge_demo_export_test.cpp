// Every player's own recording out of a multiview recording (client/demos/demo_export.hpp): one
// file a player who plays, each the bytes the one-view conversion writes; one slot alone; the
// target chosen; a recording of one view refused.
//
// ge:summary Tests every player's single-view recording exported from a multiview recording
// ge:keywords demo-export export_views every-player multiview client-recording single-player-demo
// ge:skill shooter replay
#include <cstring>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_convert.hpp"
#include "shooters_edge/client/demos/demo_export.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"

namespace {

namespace cl = shooters_edge::client;

TEST(every_player_of_a_multiview_recording_gets_his_own_client_recording) {
  const cl::MatchScript m = cl::highlight_match();
  const std::vector<uint8_t> mvd = cl::write_multiview_match(m);
  cl::DemoFormat from{}, to{};
  std::string error;
  CHECK_MSG(cl::export_source(mvd, from, error), error);
  CHECK(from == cl::DemoFormat::multiview);
  CHECK(cl::export_target(from, to) && to == cl::DemoFormat::client);
  std::vector<cl::ExportedView> views;
  CHECK_MSG(cl::export_views(mvd, -1, to, views, error), error);
  CHECK_MSG(views.size() == m.players.size(), std::to_string(views.size()));
  for (size_t i = 0; i < views.size(); i++) {
    const cl::ExportedView& v = views[i];
    CHECK(v.player == static_cast<int>(i) && v.map == m.map && v.frames > 0);
    CHECK_MSG(v.name.starts_with(m.map + "_p" + std::to_string(i)) && v.name.ends_with(".qwd"),
              v.name);
    // Each is that player's view as the one-view conversion writes it, byte for byte.
    cl::ConvertOptions one;
    one.pov = v.player;
    std::vector<uint8_t> alone;
    cl::ConvertNotes notes;
    CHECK_MSG(cl::convert_demo(mvd, to, one, alone, notes, error), error);
    CHECK(v.bytes == alone && v.frames == notes.frames);
    // And it opens as a client recording of that player.
    cl::Demo d;
    CHECK_MSG(cl::open_demo(v.bytes, d, error), error);
    CHECK(d.state.format == cl::DemoFormat::client);
  }
}

TEST(one_slot_alone_and_the_single_player_form_are_written_when_asked) {
  const cl::MatchScript m = cl::highlight_match();
  const std::vector<uint8_t> mvd = cl::write_multiview_match(m);
  std::string error;
  std::vector<cl::ExportedView> all, one;
  CHECK_MSG(cl::export_views(mvd, -1, cl::DemoFormat::client, all, error), error);
  CHECK_MSG(cl::export_views(mvd, 1, cl::DemoFormat::client, one, error), error);
  CHECK(one.size() == 1 && one[0].player == 1 && all.size() > 1 && one[0].bytes == all[1].bytes);
  std::vector<cl::ExportedView> dems;
  CHECK_MSG(cl::export_views(mvd, -1, cl::DemoFormat::single, dems, error), error);
  CHECK(dems.size() == all.size());
  for (const cl::ExportedView& v : dems) {
    CHECK_MSG(v.name.ends_with(".dem"), v.name);
    cl::Demo d;
    CHECK_MSG(cl::open_demo(v.bytes, d, error), error);
    CHECK(d.state.format == cl::DemoFormat::single);
  }
}

TEST(a_recording_of_one_view_and_a_slot_nobody_plays_in_are_refused_in_words) {
  const cl::MatchScript m = cl::highlight_match();
  const std::vector<uint8_t> mvd = cl::write_multiview_match(m);
  std::string error;
  std::vector<cl::ExportedView> views;
  CHECK(!cl::export_views(mvd, 30, cl::DemoFormat::client, views, error));
  CHECK_MSG(error.find("player 30") != std::string::npos, error);
  std::vector<uint8_t> rec;
  cl::ConvertNotes notes;
  CHECK_MSG(cl::convert_demo(mvd, cl::DemoFormat::client, {}, rec, notes, error), error);
  CHECK(!cl::export_views(rec, -1, cl::DemoFormat::client, views, error));
  CHECK_MSG(error.find("one player's view") != std::string::npos, error);
  CHECK(!cl::export_views({1, 2, 3}, -1, cl::DemoFormat::client, views, error));
}

}  // namespace

TEST(a_player_s_commands_off_the_track_go_among_his_client_recording_s_packets_by_time) {
  const cl::MatchScript m = cl::highlight_match();
  const std::vector<uint8_t> mvd = cl::write_multiview_match(m);
  std::vector<cl::ExportedView> views;
  std::string error;
  CHECK_MSG(cl::export_views(mvd, 0, cl::DemoFormat::client, views, error), error);
  if (views.empty()) return;
  std::vector<uint8_t> qwd = views[0].bytes;
  // A command every 13 ms for players 0 and 1 over the first two seconds.
  std::vector<ge::replay::TimedCommand> track;
  for (int t = 0; t < 2000; t += 13)
    for (uint32_t p = 0; p < 2; p++) {
      ge::replay::TimedCommand c;
      c.time_ms = t;
      c.command.player = p;
      c.command.msec = 13;
      c.command.buttons = p == 0 ? 1u : 2u;
      c.command.view[1] = 90.f;
      c.command.move[0] = 400.f;
      c.command.select = 0;
      track.push_back(c);
    }
  // The commands the conversion made up (no buttons) are taken out, his own put in.
  const auto commands = [](const std::vector<uint8_t>& f, int64_t& firing) {
    int64_t n = 0;
    firing = 0;
    for (size_t at = 0; at + 5 <= f.size();) {
      const uint8_t kind = f[at + 4];
      uint32_t len = 0;
      if (kind == 1) std::memcpy(&len, f.data() + at + 5, 4);
      if (kind == 0) n++, firing += f[at + 5 + 22] & 1;
      at += 5 + (kind == 0 ? 36 : kind == 1 ? 4 + len : 8);
    }
    return n;
  };
  int64_t fired = 0;
  const int64_t made_up = commands(qwd, fired);
  CHECK(fired == 0);
  const size_t before = qwd.size();
  const int64_t put = cl::with_commands(qwd, track, 0);
  CHECK_MSG(put == int64_t(track.size() / 2), std::to_string(put));
  CHECK(qwd.size() == before + size_t(put - made_up) * 41);
  CHECK(commands(qwd, fired) == put && fired == put);
  // Times never go back, and the file still plays.
  float last = -1;
  bool ordered = true;
  for (size_t at = 0; at + 5 <= qwd.size();) {
    float t = 0;
    std::memcpy(&t, qwd.data() + at, 4);
    ordered = ordered && t >= last;
    last = t;
    const uint8_t kind = qwd[at + 4];
    uint32_t n = 0;
    if (kind == 1) std::memcpy(&n, qwd.data() + at + 5, 4);
    at += 5 + (kind == 0 ? 36 : kind == 1 ? 4 + n : 8);
  }
  CHECK(ordered);
  const auto played = [&](const std::vector<uint8_t>& f, std::string& map) {
    cl::Demo d;
    int64_t frames = 0;
    if (!cl::open_demo(f, d, error)) return frames;
    while (cl::next_frame(d, error) == cl::DemoRead::frame) frames++, map = d.state.map;
    return frames;
  };
  std::string map_a, map_b;
  const int64_t frames = played(qwd, map_a);
  CHECK_MSG(frames > 0 && map_a == m.map, std::to_string(frames) + " " + error);
  CHECK(played(views[0].bytes, map_b) > 0);
  // Done twice, the same file; a player with no commands on the track keeps the made-up ones.
  const std::vector<uint8_t> once = qwd;
  CHECK(cl::with_commands(qwd, track, 0) == put && qwd == once);
  CHECK(cl::with_commands(qwd, track, 5) == 0 && qwd == once);
}
