// A client recording read into the bots' net's training rows (client/demo_rows.hpp): the commands
// a client recording keeps are exposed frame by frame, a scripted walk gives a sample a command
// with the hands the script wrote, its rows hold the net's view and picks, the rows file's header
// and size, and another format is refused.
//
// ge:summary Tests: a client recording's commands, its samples and rows, the rows file, refusal
// ge:keywords test demo rows training-rows demo_row_tracks rows_of_track gerows commands
// ge:skill shooterbots replay testing
#include <string>
#include <vector>

#include "brush/read.hpp"
#include "brush/write.hpp"
#include "check.hpp"
#include "shooter/bsp_world.hpp"
#include "shooterbots/nav.hpp"
#include "shooters_edge/client/demo.hpp"
#include "shooters_edge/client/demo_rows.hpp"
#include "shooters_edge/client/demo_write.hpp"

namespace cl = shooters_edge::client;
namespace sb = ge::shooterbots;
namespace sh = ge::shooter;

namespace {

cl::Demo walk() {
  cl::Demo d;
  std::string error;
  const bool ok = cl::open_demo(
      cl::write_client_demo(cl::loop_script("halls", {256, 192, 24}, 120, 600)), d, error);
  CHECK_MSG(ok, error.c_str());
  return d;
}

}  // namespace

TEST(a_client_recordings_commands_are_exposed_frame_by_frame) {
  cl::Demo d = walk();
  std::string error;
  int64_t commands = 0, frames = 0;
  bool angles_match = true;
  while (cl::next_frame(d, error) == cl::DemoRead::frame) {
    ++frames;
    commands += static_cast<int64_t>(d.state.commands.size());
    for (const cl::DemoCmd& c : d.state.commands)
      angles_match = angles_match && c.angles.y == d.state.angles.y;
  }
  CHECK(frames >= 600);
  CHECK(commands >= 600);
  CHECK(angles_match);
}

TEST(a_scripted_walk_reads_into_samples_and_rows) {
  const cl::Demo d = walk();
  cl::RowRead r;
  std::string error;
  CHECK_MSG(cl::demo_row_tracks(d, r, error), error.c_str());
  CHECK(r.tracks.size() == 1 && r.tracks[0].map == "halls");
  const cl::RowTrack& t = r.tracks[0];
  CHECK(t.samples.size() > 500);
  CHECK(t.segments == 1);
  // The loop turns one way all the way round.
  int turning = 0;
  for (const cl::RowSample& s : t.samples) turning += s.action.yaw_rate != 0 ? 1 : 0;
  CHECK(turning > 400);

  std::vector<uint8_t> bytes;
  ge::brush::Map map;
  sh::BspWorld bsp;
  sh::MoveWorld world;
  CHECK(ge::brush::write_bsp(ge::brush::sample_fixture(), ge::brush::Family::v29, &bytes, &error));
  CHECK(ge::brush::read_bsp(bytes, &map, &error));
  CHECK(sh::bsp_world(map, &bsp, &error));
  sb::map_world(bsp.models[0], world);
  cl::RowSet set;
  cl::rows_of_track(world, t, set);
  CHECK(set.rows() == static_cast<int64_t>(t.samples.size()));
  CHECK(set.views.size() == static_cast<size_t>(set.rows()) * sb::kNetInputs);
  // Inside the halls a wall is always within reach of some ray.
  float least = 1;
  for (int k = 0; k < sb::kNetRays; ++k)
    least = std::min(least, set.views[size_t{6} + static_cast<size_t>(k)]);
  CHECK(least < 1);

  std::vector<uint8_t> file = cl::rows_header();
  CHECK(file.size() == 8 + 12 + 4 * static_cast<size_t>(sb::kNetHeads));
  const size_t head = file.size();
  cl::append_rows(set, file);
  CHECK(file.size() ==
        head + static_cast<size_t>(set.rows()) * (4 * sb::kNetInputs + sb::kNetHeads));
}

TEST(another_format_is_refused) {
  cl::Demo d;
  std::string error;
  CHECK(cl::open_demo(cl::write_multiview_demo(cl::loop_script("halls", {256, 192, 24}, 120, 60)),
                      d, error));
  cl::RowRead r;
  CHECK(!cl::demo_row_tracks(d, r, error));
  CHECK(error.find("client recording") != std::string::npos);
}
