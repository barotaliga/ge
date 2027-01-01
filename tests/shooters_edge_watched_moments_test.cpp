// Tests: the player watched, for `controls_record` (client/demos/watched_moments.hpp and each
// game's watched row): a recording's commands reach the recorder once each and in order whatever
// the pace it is asked at, another source starts afresh, and each game's commands become the keys
// a player would press.
//
// ge:summary Tests: the watched player's moments off a recording, and each game's commands as keys
// ge:keywords test watched-moments watched-row controls_record watched-player demo-player-controls
// ge:skill input replay testing
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"
#include "input/controls_watch.hpp"
#include "shooters_edge/client/demos/demo.hpp"
#include "shooters_edge/client/demos/part_clock.hpp"
#include "shooters_edge/client/demos/watched_moments.hpp"
#include "shooters_edge/games/q1/client/q1_demo_write.hpp"
#include "shooters_edge/games/q1/client/q1_watched.hpp"
#include "shooters_edge/games/q2/client/q2_watched.hpp"
#include "shooters_edge/games/q3/client/q3_watched.hpp"

namespace cl = shooters_edge::client;
namespace gi = ge::input;
namespace gr = ge::replay;

namespace {

// The commands the recorder is given when it asks every `every` frames.
std::vector<gi::WatchedCommand> given(int every, const cl::WatchedRow& row = cl::kQ1WatchedRow) {
  const std::vector<uint8_t> bytes =
      cl::write_client_demo(cl::loop_script("halls", {256, 192, 24}, 120, 600));
  cl::Demo d;
  std::string error;
  CHECK_MSG(cl::open_demo(bytes, d, error), error);
  cl::WatchedMoments m;
  std::vector<gi::WatchedCommand> all;
  double t = -1;
  for (int frame = 0; cl::next_frame(d, error) == cl::DemoRead::frame; frame++) {
    // A picture of the window shows `every` frames of the recording and asks once.
    if (frame % every == 0) m.source("demo", &row, nullptr);
    m.frame(d, d.state.time);
    if (frame % every != every - 1) continue;
    const std::vector<gi::Watched> now = m.take();
    CHECK(!now.empty() || frame < 10);  // the first ones come before he is in
    for (const gi::Watched& w : now) {
      CHECK(w.has_commands && w.from == "demo" && w.t >= t);
      t = w.t;
      all.insert(all.end(), w.commands.begin(), w.commands.end());
    }
  }
  return all;
}

gr::PlayerCommand command(uint32_t buttons, float forward, float side, float up) {
  gr::PlayerCommand c;
  c.msec = 13;
  c.buttons = buttons;
  c.view[0] = 10, c.view[1] = 90;
  c.move[0] = forward, c.move[1] = side, c.move[2] = up;
  return c;
}

}  // namespace

TEST(a_recordings_commands_come_once_each_at_any_pace) {
  const std::vector<gi::WatchedCommand> each = given(1), seldom = given(7);
  CHECK_MSG(each.size() > 500, std::to_string(each.size()));
  // They begin and end a few frames apart, with the pictures: one is a run of the other's.
  const auto same = [](const gi::WatchedCommand& a, const gi::WatchedCommand& b) {
    return a.yaw == b.yaw && a.seconds == b.seconds;
  };
  CHECK(seldom.size() <= each.size() && seldom.size() + 20 > each.size());
  CHECK(std::search(each.begin(), each.end(), seldom.begin(), seldom.end(), same) != each.end());
}

// A machine that stood still sends one long command, which the game moves in steps of its own.
TEST(a_command_longer_than_the_game_moves_in_one_go_is_cut_in_its_steps) {
  cl::WatchedRow row = cl::kQ1WatchedRow;
  row.longest_ms = 5;
  const auto seconds = [](const std::vector<gi::WatchedCommand>& all) {
    double s = 0;
    for (const gi::WatchedCommand& c : all) s += c.seconds;
    return s;
  };
  const std::vector<gi::WatchedCommand> whole = given(1), cut = given(1, row);
  CHECK(cut.size() > whole.size() && std::abs(seconds(cut) - seconds(whole)) < 1e-6);
  for (const gi::WatchedCommand& c : cut) CHECK(c.seconds < 0.005 + 1e-5);
  CHECK(cl::kQ3WatchedRow.longest_ms == 66);
}

// A broadcast's own clock, for the commands that come beside the match.
TEST(a_broadcasts_commands_are_timed_by_its_recordings_clock) {
  // In parts of 100 ms: what comes since the one before is of that part's frame.
  cl::BroadcastClock parts;
  parts.parts = {1000, 1105, 1196};
  CHECK(1000 + parts.ahead_ms(1000) == 100);
  CHECK(1105 + parts.ahead_ms(1105) == 200 && 1196 + parts.ahead_ms(1196) == 300);
  CHECK(1196 + 50 + parts.ahead_ms(1246) == 350);  // the newest part's, until the next one came
  // Telling their own time, they count from where the reading began.
  cl::BroadcastClock told;
  told.ahead = 13 - 5013;
  CHECK(6000 + told.ahead_ms(6000) == 1000);
}

TEST(nobody_watched_gives_nothing_and_another_source_starts_afresh) {
  const std::vector<uint8_t> bytes =
      cl::write_client_demo(cl::loop_script("halls", {256, 192, 24}, 120, 200));
  cl::Demo d;
  std::string error;
  CHECK_MSG(cl::open_demo(bytes, d, error), error);
  cl::WatchedMoments m;
  CHECK(m.take().empty());
  m.source("demo", &cl::kQ1WatchedRow, nullptr);
  for (int i = 0; i < 20 && cl::next_frame(d, error) == cl::DemoRead::frame; i++)
    m.frame(d, d.state.time);
  CHECK(!m.take().empty());
  m.nobody();
  CHECK(m.take().empty());
  CHECK(cl::next_frame(d, error) == cl::DemoRead::frame);
  m.frame(d, d.state.time);
  CHECK(!m.take().empty());
  m.source("server", &cl::kQ1WatchedRow, nullptr);
  CHECK(m.take().empty());
}

TEST(each_games_commands_become_the_keys_a_player_presses) {
  int chosen = -1;
  const gr::CommandLayout q1 = cl::kQ1WatchedRow.layout();
  gi::WatchedCommand c = cl::kQ1WatchedRow.command(command(3, 800, -800, 0), q1, chosen);
  CHECK(c.forward == 1 && c.side == -1 && c.pitch == 10 && c.yaw == 90);
  CHECK(c.held == (gi::kWatchAttack | gi::kWatchJump) && c.also.empty());
  gr::PlayerCommand picks = command(0, 0, 0, 0);
  picks.select = 7;
  CHECK(cl::kQ1WatchedRow.command(picks, q1, chosen).also == "impulse 7");

  // Quake II: jump and crouch are the way up and down, and the weapon in hand tells the one asked.
  chosen = -1;
  const gr::CommandLayout q2 = cl::kQ2WatchedRow.layout();
  gr::PlayerCommand begins = command(1, 400, 0, 400);
  begins.weapon = 1;
  c = cl::kQ2WatchedRow.command(begins, q2, chosen);
  CHECK(c.forward == 1 && c.held == (gi::kWatchAttack | gi::kWatchJump) && c.also.empty());
  gr::PlayerCommand rail = command(0, 0, 0, -400);
  rail.weapon = 9;
  c = cl::kQ2WatchedRow.command(rail, q2, chosen);
  CHECK(c.held == gi::kWatchCrouch);
  CHECK_MSG(c.also == "use railgun", c.also);
  CHECK(cl::kQ2WatchedRow.command(rail, q2, chosen).also.empty());  // once

  // Quake III Arena: a walk is half the speed with the walk key held.
  chosen = -1;
  const gr::CommandLayout q3 = cl::kQ3WatchedRow.layout();
  gr::PlayerCommand walks = command(1u << 4, 64, 0, 127);
  walks.select = 2;
  c = cl::kQ3WatchedRow.command(walks, q3, chosen);
  CHECK(c.forward == 1 && c.held == (gi::kWatchWalk | gi::kWatchJump) && c.also.empty());
  walks.select = 5;
  CHECK(cl::kQ3WatchedRow.command(walks, q3, chosen).also == "weapon 5");
}
