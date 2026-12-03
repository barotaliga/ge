// Every player's own recording out of a multiview recording (client/demo_export.hpp): one file
// a player who plays, each the bytes the one-view conversion writes; one slot alone; the target
// chosen; a recording of one view refused.
//
// ge:summary Tests every player's single-view recording exported from a multiview recording
// ge:keywords demo-export export_views every-player multiview client-recording single-player-demo
// ge:skill shooter replay
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/demo.hpp"
#include "shooters_edge/client/demo_convert.hpp"
#include "shooters_edge/client/demo_export.hpp"
#include "shooters_edge/client/demo_write.hpp"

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
