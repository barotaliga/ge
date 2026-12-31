// The remix a recording's meta tells, which its video reads the other game's files by
// (games/shooters_edge/client/remix/remix_video.hpp).
//
// ge:summary Tests the remix a demo's meta tells for its video: series, replay files, none
// ge:keywords remix demovideo serverinfo meta ged geds
// ge:skill shooter replay
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "check.hpp"
#include "replay/series.hpp"
#include "replay/stream.hpp"
#include "shooters_edge/client/remix/remix_video.hpp"

namespace gr = ge::replay;
namespace cl = shooters_edge::client;

namespace {

// A replay file of one level whose header meta is `meta`.
std::vector<uint8_t> ged(gr::Meta meta) {
  gr::StreamHeader h;
  h.game = "shooters_edge";
  h.game_version = 2;
  h.meta = std::move(meta);
  h.tracks = {{1, gr::TrackKind::messages, gr::TrackCodec::stored, "multiview"}};
  std::vector<uint8_t> out;
  gr::StreamWriter w;
  gr::stream_begin(w, h, out);
  gr::stream_add(w, 1, 0, std::vector<uint8_t>(8, 1));
  gr::stream_end_block(w, true);
  gr::stream_finish(w, {{"duration_ms", "100"}});
  return out;
}

const gr::Meta kRemixed = {{"map", "base1"},
                           {"serverinfo", "cr_enabled\t1"},
                           {"serverinfo", "cr_items\tq1"},
                           {"serverinfo", "cr_monsters\tq1"},
                           {"serverinfo", "cr_sounds\tq1"}};

}  // namespace

TEST(a_series_recorded_under_remix_tells_its_video_the_remix) {
  std::vector<uint8_t> s;
  gr::series_begin(s, {{"kind", "campaign"}});
  std::string error;
  CHECK_MSG(gr::series_add(s, "base1", ged(kRemixed), error), error);
  const cl::RemixSettings told = cl::demo_remix(s);
  CHECK(told.enabled);
  CHECK(told.items == "q1");
  CHECK(told.monsters == "q1");
  CHECK(told.sounds == "q1");
}

TEST(a_replay_file_recorded_under_remix_tells_it_too) {
  const cl::RemixSettings told = cl::demo_remix(ged(kRemixed));
  CHECK(told.enabled && told.items == "q1");
}

TEST(a_recording_without_remix_or_another_file_tells_none) {
  CHECK(!cl::demo_remix(ged({{"map", "base1"}, {"serverinfo", "deathmatch\t0"}})).enabled);
  const std::vector<uint8_t> other = {'I', 'D', 'P', 'O', 0, 1, 2, 3};
  CHECK(!cl::demo_remix(other).enabled);
  CHECK(!cl::demo_remix({}).enabled);
}
