// A recording's level read ahead for its models (games/shooters_edge/client/demos/demo_ahead.hpp):
// the list the level ends with, read on a copy that leaves the reader where it stood, and no
// further than the level's end.
//
// ge:summary Tests the level read ahead for its models: the level's list, the reader untouched
// ge:keywords test demo models ahead level_models_ahead
// ge:skill replay testing
#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_ahead.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"

namespace cl = shooters_edge::client;

TEST(a_levels_models_are_read_ahead_to_its_end_and_no_further) {
  // Two levels in one recording: halls, then yard.
  std::vector<uint8_t> two =
      cl::write_single_demo(cl::loop_script("halls", {128, 192, 24}, 64, 90));
  const std::vector<uint8_t> next =
      cl::write_single_demo(cl::loop_script("yard", {128, 192, 24}, 32, 60));
  two.resize(two.size() - 17);  // the first's disconnect
  const size_t head =
      static_cast<size_t>(std::find(next.begin(), next.end(), uint8_t{'\n'}) - next.begin()) + 1;
  two.insert(two.end(), next.begin() + static_cast<long>(head), next.end());
  cl::Demo d;
  std::string error;
  CHECK_MSG(cl::open_demo(two, d, error), error);
  while (d.state.map.empty() && cl::next_frame(d, error) == cl::DemoRead::frame) {
  }
  CHECK(d.state.map == "halls" && !d.state.models.empty());
  const std::vector<std::string> before = d.state.models;
  const int64_t frames = d.state.frames;
  const std::vector<std::string> ahead = cl::level_models_ahead(d);
  // The level's own list (it never grows in this recording), none of the next level's names.
  CHECK(ahead == before);
  CHECK(std::find(ahead.begin(), ahead.end(), "maps/yard.bsp") == ahead.end());
  // The reader is where it stood.
  CHECK(d.state.frames == frames && d.state.models == before && d.state.map == "halls");
}
