// Shooter's Edge's half of replay export and replay merge (cli/demo_formats.hpp), there and
// back: a multiview recording of a match cut into every player's own recording by the engine's
// export, in the usual format and in the one asked for; then two of those views merged again
// by the engine's merge, each read into a timeline and placed on the match's.
//
// ge:summary Tests Shooter's Edge's demo writers and view readers through the engine's export and merge
// ge:keywords test demo-format view-reader replay-export replay-merge round-trip multiview
// ge:skill agent-interface replay
#include <string>
#include <vector>

#include "check.hpp"
#include "replay/export.hpp"
#include "replay/merge.hpp"
#include "shooters_edge/cli/demo_formats.hpp"
#include "shooters_edge/client/demo.hpp"
#include "shooters_edge/client/demo_v2.hpp"
#include "shooters_edge/client/demo_write.hpp"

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

}  // namespace
