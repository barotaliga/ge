// Tests: the keys shown over a demo (games/shooters_edge/client/demo_keys.hpp). A client
// recording's own commands and a packed one's commands track both give the watched player's keys;
// at a time the last command's moves are the keys lit and the path before it the view's turn, or
// the pointer's counts where the recording kept them; opening a packed recording reads the track;
// bytes with no input say why; the drawing draws.
//
// ge:summary Tests: the keys over a demo read off a recording, a player's at a time, and drawn
// ge:keywords test demo_keys keys-overlay demo-inputs mouse-path
// ge:skill replay shooter testing
#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"
#include "shooters_edge/client/demo.hpp"
#include "shooters_edge/client/demo_keys.hpp"
#include "shooters_edge/client/demo_v2.hpp"
#include "shooters_edge/q1/client/q1_demo_write.hpp"
#include "ui/draw.hpp"

namespace cl = shooters_edge::client;

namespace {

std::vector<uint8_t> walk() {
  return cl::write_client_demo(cl::loop_script("halls", {256, 192, 24}, 120, 600));
}

}  // namespace

TEST(a_client_recording_gives_its_players_keys) {
  const std::vector<uint8_t> bytes = walk();
  cl::DemoKeys keys;
  std::string why;
  CHECK_MSG(cl::demo_keys_of(bytes, keys, why), why);
  CHECK(keys.commands.size() >= 600);
  CHECK(keys.layout.by == "client");
  const size_t half = keys.commands.size() / 2;
  const double mid = static_cast<double>(keys.commands[half].time_ms) / 1000.0;
  const cl::KeysNow now = cl::keys_now(keys, keys.commands.front().command.player, mid);
  CHECK(now.any);
  CHECK(now.move[0] > 0);  // the loop walks forward throughout
  CHECK(!now.path_counts);
  CHECK(now.path.size() >= 2);
  CHECK(std::abs(now.path.back().x) > 0);  // the loop's turn moves the path sideways

  // Before the first command, and for a slot that never played: nothing.
  CHECK(!cl::keys_now(keys, keys.commands.front().command.player, -1).any);
  CHECK(!cl::keys_now(keys, 31, mid).any);
}

TEST(a_packed_recording_with_counts_gives_the_pointers_path) {
  const std::vector<uint8_t> bytes = walk();
  cl::DemoKeys own;
  CHECK(cl::recording_keys(bytes, own));
  cl::DemoPackOptions options;
  for (size_t i = 0; i < own.commands.size(); i++) options.mouse.push_back({-3, 1});
  std::vector<uint8_t> packed;
  std::string error;
  CHECK_MSG(cl::pack_demo(bytes, packed, error, options), error);

  cl::DemoKeys keys;
  CHECK(cl::track_keys(packed, keys));
  CHECK(keys.commands.size() == own.commands.size());
  const size_t half = keys.commands.size() / 2;
  const double mid = static_cast<double>(keys.commands[half].time_ms) / 1000.0;
  const cl::KeysNow now = cl::keys_now(keys, keys.commands.front().command.player, mid);
  CHECK(now.path_counts);
  CHECK(now.path.size() >= 3);
  const ge::ui::Vec2 end = now.path.back();
  const float n = static_cast<float>(now.path.size() - 1);
  CHECK(end.x == -3 * n && end.y == 1 * n);

  // Opening the packed recording reads the track for the window.
  cl::Demo d;
  CHECK_MSG(cl::open_demo(packed, d, error), error);
  CHECK(d.keys != nullptr && d.keys->commands.size() == own.commands.size());
  CHECK(!cl::track_keys(bytes, keys));  // the recording itself has no track
}

TEST(bytes_without_input_say_why) {
  cl::DemoKeys keys;
  std::string why;
  CHECK(!cl::demo_keys_of(std::vector<uint8_t>(64, 7), keys, why));
  CHECK(!why.empty());
  CHECK(keys.commands.empty());
}

TEST(the_keys_are_drawn) {
  cl::DemoKeys keys;
  std::string why;
  CHECK_MSG(cl::demo_keys_of(walk(), keys, why), why);
  const cl::KeysNow now = cl::keys_now(keys, keys.commands.front().command.player,
                                       static_cast<double>(keys.commands.back().time_ms) / 1000);
  ge::ui::DrawList dl;
  dl.begin(1280, 720);
  const float h = cl::draw_demo_keys(dl, now, keys, 20, 400, 28, ge::hud::Style{});
  CHECK(h >= 3 * 28);
  CHECK(dl.size() > 10);
}
