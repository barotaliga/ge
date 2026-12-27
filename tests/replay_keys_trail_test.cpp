// The keys overlay's input (replay/keys_trail.hpp): tracks settled, sources tried in turn, one
// player's moment and trail, the pointer's path.
//
// ge:summary Tests the keys overlay's input: tracks, sources, moments, pointer paths
// ge:keywords keys-overlay input-track moment trail mouse-path test
// ge:skill replay
#include "replay/keys_trail.hpp"

#include <array>
#include <cstdint>
#include <string>
#include <vector>

#include "check.hpp"

using namespace ge;
using namespace ge::replay;

namespace {
TimedCommand at(int64_t ms, uint32_t player, uint32_t buttons = 0) {
  TimedCommand t;
  t.time_ms = ms;
  t.command.player = player;
  t.command.buttons = buttons;
  return t;
}

TimedCommand turned(int64_t ms, float pitch, float yaw) {
  TimedCommand t = at(ms, 1);
  t.command.view[0] = pitch;
  t.command.view[1] = yaw;
  return t;
}

// Slot 1 every 100 ms from 0 to 900, slot 2 in between; slot 1 holds bit 0 from 600 on.
InputTrack two_players() {
  InputTrack track;
  for (int64_t ms = 0; ms < 1000; ms += 100) {
    track.commands.push_back(at(ms, 1, ms >= 600 ? 1u : 0u));
    track.commands.push_back(at(ms + 50, 2));
  }
  track.summary = settle_track(track.commands);
  return track;
}
}  // namespace

TEST(settling_sorts_by_time_and_keeps_ties_in_order) {
  InputTrack track;
  track.commands = {at(20, 7), at(10, 1), at(10, 2)};
  track.summary = settle_track(track.commands);
  CHECK(track.commands[0].command.player == 1);
  CHECK(track.commands[1].command.player == 2);
  CHECK(track.commands[2].time_ms == 20);
}

TEST(settling_notes_every_button_held_and_any_crouch) {
  InputTrack track;
  track.commands = {at(0, 1, 4), at(5, 2, 1)};
  track.commands[1].command.move[2] = -200;
  track.summary = settle_track(track.commands);
  CHECK(track.summary.bits_ever_down == 5);
  CHECK(track.summary.ever_lower);
}

TEST(bytes_that_are_no_replay_file_go_to_the_games_own_reader) {
  InputSources sources;
  sources.own_reader = [](std::span<const uint8_t>, CommandLayout&,
                          std::vector<TimedCommand>& out) {
    out = {at(9, 3), at(4, 3)};
    return true;
  };
  const std::vector<uint8_t> junk{1, 2, 3};
  std::string say;
  const std::optional<InputTrack> track = find_input(junk, sources, say);
  CHECK(track && track->commands.front().time_ms == 4);
  CHECK(say.empty());
}

TEST(with_no_commands_anywhere_the_games_sentence_is_said) {
  InputSources sources;
  sources.no_keys = "This recording kept no keys.";
  const std::vector<uint8_t> junk{9};
  std::string say;
  CHECK(!find_input(junk, sources, say));
  CHECK(say == "This recording kept no keys.");
}

// A match's worth of commands, two players', their times uneven and often tied: the trail is
// what a walk from the recording's start gathers, at its start, its middle, its end and past it.
// One player leaves halfway, so their last trail is asked long after it.
TEST(a_long_recordings_trail_is_what_a_walk_from_its_start_finds) {
  InputTrack track;
  constexpr uint32_t kCount = 500000;
  for (uint32_t n = 0; n < kCount; ++n) {
    const int64_t ms = int64_t{n} * 2 + int64_t{n % 7} * 3;
    const uint32_t player = n < kCount / 2 && n % 3 != 0 ? 4 : 9;
    track.commands.push_back(at(ms, player, n));
  }
  track.summary = settle_track(track.commands);
  CHECK(track.summary.players.size() == 2);
  CHECK(track.summary.places.size() == kCount);

  const auto walked = [&](uint32_t player, int64_t until) {
    std::vector<TimedCommand> theirs;
    for (const TimedCommand& t : track.commands)
      if (t.command.player == player && t.time_ms <= until) theirs.push_back(t);
    std::vector<uint32_t> held;
    for (const TimedCommand& t : theirs)
      if (t.time_ms >= theirs.back().time_ms - kTrailMs) held.push_back(t.command.buttons);
    return held;
  };
  for (const uint32_t player : {4u, 9u, 5u}) {
    for (const int64_t ms : {-1, 0, 40, 499'990, 500'600, 999'990, 2'000'000}) {
      std::vector<uint32_t> held;
      for (const PlayerCommand& c : held_at(track, player, static_cast<double>(ms)))
        held.push_back(c.buttons);
      CHECK_MSG(held == walked(player, ms), std::to_string(player) + " at " + std::to_string(ms));
    }
  }
  // Half a second at two milliseconds a command, never the match behind it.
  CHECK(held_at(track, 9, 999'990).size() < 300);
}

TEST(the_latest_command_is_the_players_last_at_or_before_the_rounded_time) {
  CHECK(held_at(two_players(), 1, 599.5).back().buttons == 1);
  CHECK(held_at(two_players(), 1, 599.4).back().buttons == 0);
}

TEST(the_trail_reaches_half_a_second_back_in_run_order) {
  const std::vector<PlayerCommand> trail = held_at(two_players(), 1, 900);
  CHECK(trail.size() == 6);
  CHECK(trail.back().buttons == 1 && trail.front().buttons == 0);
}

TEST(a_shorter_trail_takes_fewer_commands) {
  CHECK(held_at(two_players(), 2, 950, 100).size() == 2);
}

TEST(before_a_players_first_command_there_is_no_trail) {
  CHECK(held_at(two_players(), 2, 40).empty());
}

TEST(raw_counts_are_summed_from_the_first_command) {
  std::vector<PlayerCommand> trail(3);
  trail[0].mouse[0] = 5;
  trail[1].mouse[1] = -3;
  trail[2].mouse[0] = 2;
  bool counts = false;
  const std::vector<ui::Vec2> trace = aim_trace(trail, counts);
  CHECK(counts && trace.size() == 3);
  CHECK(trace[2].x == 7 && trace[2].y == -3);
}

TEST(view_turns_go_the_short_way_and_left_is_minus_x) {
  std::vector<PlayerCommand> trail;
  for (const TimedCommand& t : {turned(0, 0, 350), turned(10, 5, 10), turned(20, 2, 15)})
    trail.push_back(t.command);
  bool counts = true;
  const std::vector<ui::Vec2> trace = aim_trace(trail, counts);
  CHECK(!counts && trace.size() == 2);
  CHECK(trace[0].x == -20 && trace[0].y == 5);
  CHECK(trace[1].x == -25 && trace[1].y == 2);
}

TEST(moving_forward_lights_the_top_of_the_cross) {
  InputTrack track = two_players();
  track.commands.back().command.move[0] = 320;
  const hud::KeysPicture pic = keys_picture(track, 2, 2000);
  CHECK((pic.cross == std::array<bool, 4>{true, false, false, false}));
}

TEST(jump_and_fire_follow_the_buttons_the_layout_names) {
  InputTrack track = two_players();
  track.layout.buttons = "attack jump";
  const hud::KeysPicture pic = keys_picture(track, 1, 900);
  CHECK(pic.fire && !pic.jump);
}

TEST(only_named_buttons_someone_used_get_an_extra_key) {
  InputTrack track = two_players();
  track.layout.buttons = "use jump";
  track.commands.front().command.move[2] = -5;
  track.summary = settle_track(track.commands);
  const hud::KeysPicture pic = keys_picture(track, 1, 900);
  CHECK(pic.extras.size() == 2);
  CHECK(pic.extras[0].label == "USE" && pic.extras[0].down);
  CHECK(pic.extras[1].label == "DUCK" && !pic.extras[1].down);
}

TEST(before_the_first_command_the_extra_keys_exist_but_none_is_down) {
  InputTrack track = two_players();
  track.layout.buttons = "use";
  const hud::KeysPicture pic = keys_picture(track, 2, 10);
  CHECK(pic.extras.size() == 1 && !pic.extras[0].down);
  CHECK(pic.trace.empty());
}
