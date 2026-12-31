// Tests: the keys shown over a demo (`demo_keys`, replay/keys_trail.hpp) read off this game's
// recordings: a client recording's own commands, and a packed one's commands track with the
// pointer's counts, which opening the recording reads for the window.
//
// ge:summary Tests: the keys over a demo read off a client recording and a packed one
// ge:keywords test demo_keys keys-overlay demo-inputs mouse-path recorded_commands
// ge:skill replay shooter testing
#include <cmath>
#include <optional>
#include <string>
#include <vector>

#include "check.hpp"
#include "replay/keys_trail.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/demo_commands.hpp"
#include "shooters_edge/client/demos/demo_v2.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"

namespace cl = shooters_edge::client;
namespace rp = ge::replay;

namespace {

std::vector<uint8_t> walk() {
  return cl::write_client_demo(cl::loop_script("halls", {256, 192, 24}, 120, 600));
}

double middle_ms(const rp::InputTrack& t) {
  const size_t middle = t.commands.size() / 2;
  return static_cast<double>(t.commands[middle].time_ms);
}

}  // namespace

TEST(a_client_recording_gives_its_players_keys) {
  const std::vector<uint8_t> bytes = walk();
  std::string why;
  CHECK(!rp::find_input(bytes, {}, why));  // the recording itself has no track
  const std::optional<rp::InputTrack> keys = rp::find_input(bytes, cl::recording_input(), why);
  CHECK(keys);
  if (!keys) return;
  CHECK(keys->commands.size() >= 600 && keys->layout.by == "client");
  const ge::hud::KeysPicture now =
      rp::keys_picture(*keys, keys->commands.front().command.player, middle_ms(*keys));
  CHECK(now.cross[0]);  // the loop walks forward throughout
  CHECK(!now.trace_in_counts && now.trace.size() >= 2);
  CHECK(std::abs(now.trace.back().x) > 0);  // the loop's turn moves the path sideways
}

TEST(a_packed_recording_with_counts_gives_the_pointers_path) {
  const std::vector<uint8_t> bytes = walk();
  std::string why;
  const std::optional<rp::InputTrack> own = rp::find_input(bytes, cl::recording_input(), why);
  CHECK(own);
  if (!own) return;
  cl::DemoPackOptions options;
  for (size_t i = 0; i < own->commands.size(); i++) options.mouse.push_back({-3, 1});
  std::vector<uint8_t> packed;
  std::string error;
  CHECK_MSG(cl::pack_demo(bytes, packed, error, options), error);

  // Opening the packed recording reads the track for the window.
  cl::Demo d;
  CHECK_MSG(cl::open_demo(packed, d, error), error);
  CHECK(d.keys != nullptr && d.keys->commands.size() == own->commands.size());
  if (d.keys == nullptr) return;
  const ge::hud::KeysPicture now =
      rp::keys_picture(*d.keys, d.keys->commands.front().command.player, middle_ms(*d.keys));
  CHECK(now.trace_in_counts && now.trace.size() >= 3);
  const float n = static_cast<float>(now.trace.size());  // a point a command
  CHECK(now.trace.back().x == -3 * n && now.trace.back().y == n);
}

TEST(bytes_without_input_say_why) {
  std::string why;
  CHECK(!rp::find_input(std::vector<uint8_t>(64, 7), cl::recording_input("none"), why));
  CHECK(why == "none");
}
