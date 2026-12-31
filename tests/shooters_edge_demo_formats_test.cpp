// Shooter's Edge's half of replay export and replay merge (cli/demo_formats.hpp), there and
// back: a multiview recording of a match cut into every player's own recording by the engine's
// export, in the usual format and in the one asked for; then two of those views merged again
// by the engine's merge, each read into a timeline and placed on the match's.
//
// ge:summary Tests the game's demo writers and view readers through the engine's export and merge
// ge:keywords test demo-format view-reader replay-export replay-merge round-trip multiview
// ge:skill agent-interface replay
#include <algorithm>
#include <string>
#include <vector>

#include "check.hpp"
#include "replay/export.hpp"
#include "replay/merge.hpp"
#include "shooters_edge/cli/demo_formats.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_v2.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace rp = ge::replay;

// The match's multiview recording as the replay file `demos pack` writes.
std::vector<uint8_t> packed_match(const cl::MatchScript& m) {
  std::vector<uint8_t> ged;
  std::string error;
  CHECK_MSG(cl::pack_demo(cl::write_multiview_match(m), ged, error), error);
  return ged;
}

TEST(a_multiview_recording_is_cut_into_every_players_recording_by_the_engines_export) {
  const cl::MatchScript m = cl::highlight_match();
  const std::vector<uint8_t> mvd = packed_match(m);
  const std::vector<rp::DemoFormat> formats = shooters_edge::cli::se_demo_formats();
  rp::ExportResult made;
  std::string error;
  CHECK_MSG(rp::export_demos(mvd, {}, formats, made, error), error);
  CHECK_MSG(made.files.size() == m.players.size() && made.levels == 1,
            std::to_string(made.files.size()));
  for (const rp::ExportFile& f : made.files) {
    CHECK_MSG(f.name.ends_with(".qwd") && f.map == m.map && !f.player.name.empty(), f.name);
    cl::Demo d;
    CHECK_MSG(cl::open_demo(f.bytes, d, error), error);
    CHECK(d.state.format == cl::DemoFormat::client);
  }
  if (made.files.size() < 2) return;
  // One player by name, as a single-player demo.
  rp::ExportAsk ask;
  ask.player = made.files[1].player.name;
  ask.extension = "dem";
  rp::ExportResult one;
  CHECK_MSG(rp::export_demos(mvd, ask, formats, one, error), error);
  CHECK(one.files.size() == 1 && one.files[0].player.id == made.files[1].player.id);
  CHECK_MSG(one.files[0].name.ends_with(".dem"), one.files[0].name);
  // A format the recording is never written as is refused in words.
  ask.extension = "dm_68";
  rp::ExportResult none;
  CHECK(!rp::export_demos(mvd, ask, formats, none, error) || none.files.empty());
}

// A recording kept across a map change and brought in as one replay file: a recording a
// player a level.
TEST(a_multiview_recording_through_a_map_change_is_cut_a_player_a_level) {
  const cl::MatchScript halls = cl::highlight_match("halls"), yard = cl::highlight_match("yard");
  std::vector<uint8_t> two = cl::write_multiview_match(halls);
  const std::vector<uint8_t> next = cl::write_multiview_match(yard);
  two.resize(two.size() - 17);  // the first's disconnect
  two.insert(two.end(), next.begin(), next.end());
  std::vector<uint8_t> ged;
  std::string error;
  CHECK_MSG(cl::pack_demo(two, ged, error), error);
  rp::ExportResult made;
  CHECK_MSG(rp::export_demos(ged, {}, shooters_edge::cli::se_demo_formats(), made, error), error);
  CHECK_MSG(made.levels == 2 && made.files.size() == halls.players.size() * 2,
            std::to_string(made.levels) + " levels, " + std::to_string(made.files.size()));
  int on_halls = 0, on_yard = 0;
  for (const rp::ExportFile& f : made.files) {
    on_halls += f.map == "halls" ? 1 : 0;
    on_yard += f.map == "yard" ? 1 : 0;
    // Each is that one level's and no more.
    cl::Demo d;
    CHECK_MSG(cl::open_demo(f.bytes, d, error), error);
    while (cl::next_frame(d, error) == cl::DemoRead::frame) {
    }
    CHECK_MSG(d.state.levels == 1 && d.state.map == f.map && d.state.frames > 0, f.name);
  }
  CHECK(on_halls == static_cast<int>(halls.players.size()) && on_yard == on_halls);
}

TEST(two_players_recordings_of_one_match_are_read_and_placed_by_the_engines_merge) {
  const cl::MatchScript m = cl::highlight_match();
  const std::vector<uint8_t> mvd = packed_match(m);
  rp::ExportResult made;
  std::string error;
  CHECK_MSG(rp::export_demos(mvd, {}, shooters_edge::cli::se_demo_formats(), made, error), error);
  CHECK(made.files.size() >= 2);
  if (made.files.size() < 2) return;
  const std::vector<rp::ViewReader> readers = shooters_edge::cli::se_view_readers();
  const std::vector<rp::MergeInput> inputs = {{"first", made.files[0].bytes},
                                              {"second", made.files[1].bytes}};
  std::vector<uint8_t> series;
  rp::MergedViews merged;
  CHECK_MSG(rp::merge_views(inputs, readers, {}, "the match", series, merged, error), error);
  CHECK_MSG(merged.levels.size() == 1 && merged.levels[0] == m.map && merged.views.size() == 2,
            std::to_string(merged.views.size()));
  for (const rp::ViewEntry& v : merged.views) {
    CHECK_MSG(v.sync.placed && v.sync.offset_ms == 0, v.sync.note);
    CHECK(v.level == 0);
  }
  if (merged.views.size() == 2) {
    CHECK(merged.views[0].player == made.files[0].player.id);
    CHECK(merged.views[1].player == made.files[1].player.id);
  }
  // The whole match's recording is no single view: no reader takes it.
  const std::vector<rp::MergeInput> whole = {{"all", mvd}};
  CHECK(!rp::merge_views(whole, readers, {}, "", series, merged, error));
}

TEST(a_demo_kept_through_a_map_change_is_read_as_a_view_a_level) {
  std::vector<uint8_t> two =
      cl::write_single_demo(cl::loop_script("halls", {128, 192, 24}, 64, 90));
  const std::vector<uint8_t> next =
      cl::write_single_demo(cl::loop_script("yard", {128, 192, 24}, 32, 60));
  two.resize(two.size() - 17);  // the first's disconnect
  const size_t head =
      static_cast<size_t>(std::find(next.begin(), next.end(), uint8_t{'\n'}) - next.begin()) + 1;
  two.insert(two.end(), next.begin() + static_cast<long>(head), next.end());
  const std::vector<rp::ViewReader> readers = shooters_edge::cli::se_view_readers();
  CHECK(readers.size() == 1 && readers[0].mine(two));
  std::vector<rp::ReadView> views;
  std::string error;
  CHECK_MSG(readers[0].read(two, views, error), error);
  CHECK(views.size() == 2);
  if (views.size() != 2) return;
  CHECK(views[0].level == "halls" && views[1].level == "yard");
  CHECK(!views[0].ged.empty() && !views[1].ged.empty() && views[0].ged != views[1].ged);
  CHECK(views[1].timeline.start_ms == 0 && views[1].timeline.end_ms > 0);
}

}  // namespace
