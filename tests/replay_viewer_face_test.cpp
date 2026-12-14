// The viewer's face (engine/replay/viewer_face.hpp): typed times, speed steps, the keys, the bar's
// linger and pointer, and one step's asks turned into one seek.
//
// ge:summary Tests: viewer face times, speeds, keys, bar, the step's plan
// ge:keywords test replay viewer face read_clock_text speed_after press_key plan_step
// ge:skill replay testing
// ge:test tests/replay_viewer_face_test.cpp
#include <optional>
#include <vector>

#include "check.hpp"
#include "replay/viewer_face.hpp"
#include "replay/viewer_step.hpp"

namespace gr = ge::replay;

namespace {

constexpr uint16_t kSpace = 44, kRight = 79, kLeft = 80, kUp = 82, kDown = 81;
constexpr uint16_t kPageDown = 78, kPageUp = 75, kHome = 74, kEnd = 77, kF1 = 58;

gr::Highlight moment(double from, const char* text) {
  gr::Highlight h = gr::highlight_at(from + 1, 1, 0, text);
  h.from_s = from;
  h.to_s = from + 3;
  return h;
}

// A recording 100 s long, scanned, the playhead at 40.
gr::StepFacts at_forty(std::span<const gr::Highlight> list = {}) {
  gr::StepFacts f;
  f.times.scanned_s = 100;
  f.times.played_s = 40;
  f.times.playhead_s = 40;
  f.highlights = list;
  f.now = 7;
  return f;
}

}  // namespace

TEST(typed_times_read_one_to_three_parts) {
  CHECK(gr::read_clock_text("83") == std::optional<double>(83));
  CHECK(gr::read_clock_text("1:23") == std::optional<double>(83));
  CHECK(gr::read_clock_text("1:02:03") == std::optional<double>(3723));
  CHECK(gr::read_clock_text("1.5") == std::optional<double>(1.5));
}

TEST(typed_times_refuse_anything_else) {
  CHECK(!gr::read_clock_text(""));
  CHECK(!gr::read_clock_text("1:2:3:4"));
  CHECK(!gr::read_clock_text("-5"));
  CHECK(!gr::read_clock_text("1::2"));
  CHECK(!gr::read_clock_text("2m"));
}

TEST(speeds_step_up_and_down_their_ladder) {
  CHECK(gr::speed_after(1, 1) == 2);
  CHECK(gr::speed_after(1, -1) == 0.5);
  CHECK(gr::speed_after(8, 1) == 8);
  CHECK(gr::speed_after(0.25, -1) == 0.25);
}

TEST(a_typed_speed_steps_to_the_nearest_rung_that_way) {
  CHECK(gr::speed_after(3, 1) == 4);
  CHECK(gr::speed_after(3, -1) == 2);
  CHECK(gr::speed_after(15, -1) == 8);
}

TEST(space_toggles_pause_and_keeps_the_bar) {
  gr::ViewerFace face;
  CHECK(gr::press_key(face, kSpace, 100, 2));
  CHECK(face.paused);
  CHECK(face.bar_until == 2 + gr::kBarLingerS);
}

TEST(arrows_skip_by_the_settings_and_step_the_speed) {
  gr::ViewerFace face;
  gr::press_key(face, kRight, 100, 0);
  gr::press_key(face, kLeft, 100, 0);
  CHECK(face.asks.skip_s == 10);
  gr::press_key(face, kUp, 100, 0);
  gr::press_key(face, kUp, 100, 0);
  gr::press_key(face, kDown, 100, 0);
  CHECK(face.settings.speed == 2);
}

TEST(page_keys_ask_highlights_and_home_and_end_ask_seeks) {
  gr::ViewerFace face;
  gr::press_key(face, kPageDown, 100, 0);
  gr::press_key(face, kPageDown, 100, 0);
  gr::press_key(face, kPageUp, 100, 0);
  CHECK(face.asks.hops == 1);
  gr::press_key(face, kEnd, 100, 0);
  CHECK(face.asks.seek_s == 99);
  gr::press_key(face, kHome, 100, 0);
  CHECK(face.asks.seek_s == 0);
}

TEST(end_on_a_short_recording_never_goes_below_zero) {
  gr::ViewerFace face;
  gr::press_key(face, kEnd, 0.4, 0);
  CHECK(face.asks.seek_s == 0);
}

TEST(other_keys_are_not_the_faces) {
  gr::ViewerFace face;
  CHECK(!gr::press_key(face, kF1, 100, 0));
  CHECK(face.bar_until < 0);
}

TEST(the_bar_follows_its_setting) {
  gr::ViewerFace face;
  face.settings.bar = 0;
  face.paused = true;
  CHECK(!gr::bar_shown(face, 0));
  face.settings.bar = 2;
  face.paused = false;
  CHECK(gr::bar_shown(face, 0));
}

TEST(on_touch_the_bar_shows_a_while_or_while_paused) {
  gr::ViewerFace face;
  gr::linger(face, 10);
  CHECK(gr::bar_shown(face, 12.9));
  CHECK(!gr::bar_shown(face, 13.1));
  face.paused = true;
  CHECK(gr::bar_shown(face, 50));
}

TEST(moving_the_pointer_keeps_the_bar) {
  gr::ViewerFace face;
  const ge::ui::PlayBarLayout layout = ge::ui::play_bar_layout(640, 480);
  gr::pointer_frame(face, layout, 100, 5, 5, false, 20);
  CHECK(face.bar_until == 20 + gr::kBarLingerS);
  gr::pointer_frame(face, layout, 100, 5, 5, false, 30);
  CHECK(face.bar_until == 20 + gr::kBarLingerS);
}

TEST(a_press_held_while_the_bar_was_hidden_is_not_new) {
  gr::ViewerFace face;
  face.settings.bar = 0;
  const ge::ui::PlayBarLayout layout = ge::ui::play_bar_layout(640, 480);
  const float bx = layout.button.x + 0.5f * layout.button.w;
  const float by = layout.button.y + 0.5f * layout.button.h;
  gr::pointer_frame(face, layout, 100, bx, by, true, 0);
  face.settings.bar = 2;
  gr::pointer_frame(face, layout, 100, bx, by, true, 0);
  CHECK(!face.paused);
}

TEST(a_press_on_the_bars_button_toggles_pause) {
  gr::ViewerFace face;
  face.settings.bar = 2;
  const ge::ui::PlayBarLayout layout = ge::ui::play_bar_layout(640, 480);
  const float bx = layout.button.x + 0.5f * layout.button.w;
  const float by = layout.button.y + 0.5f * layout.button.h;
  CHECK(!layout.hit.contains(bx, by));
  gr::pointer_frame(face, layout, 100, bx, by, true, 0);
  CHECK(face.paused);
}

TEST(a_skip_seeks_from_the_playhead_never_below_zero) {
  gr::ViewerFace face;
  face.asks.skip_s = -70;
  const gr::StepPlan plan = gr::plan_step(face, at_forty());
  CHECK(plan.seek_s == std::optional<double>(0));
  CHECK(face.asks.skip_s == 0);
}

TEST(a_skip_adds_to_a_seek_already_asked) {
  gr::ViewerFace face;
  face.asks.seek_s = 10;
  face.asks.skip_s = 5;
  CHECK(gr::plan_step(face, at_forty()).seek_s == std::optional<double>(15));
}

TEST(a_seek_is_held_half_a_second_short_of_the_end) {
  gr::ViewerFace face;
  face.asks.seek_s = 500;
  const gr::StepPlan plan = gr::plan_step(face, at_forty());
  CHECK(plan.seek_s == std::optional<double>(99.5));
  CHECK(face.asks.seek_s < 0);
}

TEST(the_length_is_never_shorter_than_what_was_played) {
  gr::ViewerFace face;
  face.asks.seek_s = 500;
  gr::StepFacts f = at_forty();
  f.times.scanned_s = -1;
  f.times.played_s = 60;
  CHECK(gr::plan_step(face, f).seek_s == std::optional<double>(59.5));
}

TEST(a_share_waits_for_the_scans_length) {
  gr::ViewerFace face;
  face.asks.share.at = 0.5;
  gr::StepFacts f = at_forty();
  f.times.scanned_s = -1;
  const gr::StepPlan plan = gr::plan_step(face, f);
  CHECK(!plan.seek_s);
  CHECK(plan.lines.size() == 1 && plan.lines[0].what == gr::StepNote::share_unknown);
  CHECK(face.asks.share.at < 0);
}

TEST(a_share_seeks_and_a_share_skip_skips) {
  gr::ViewerFace face;
  face.asks.share.at = 2;  // held to the whole length
  CHECK(gr::plan_step(face, at_forty()).seek_s == std::optional<double>(99.5));
  face.asks.share.by = -0.1;
  CHECK(gr::plan_step(face, at_forty()).seek_s == std::optional<double>(30));
}

TEST(the_end_goes_two_seconds_short_and_stops_at_an_intermission) {
  gr::ViewerFace face;
  face.asks.finish = true;
  gr::StepFacts f = at_forty();
  f.times.scanned_s = 99.2;
  const gr::StepPlan plan = gr::plan_step(face, f);
  CHECK(plan.seek_s == std::optional<double>(98));
  CHECK(plan.stop_at_intermission);
}

TEST(the_end_too_near_says_so_and_stays) {
  gr::ViewerFace face;
  face.asks.finish = true;
  gr::StepFacts f = at_forty();
  f.times.playhead_s = 97;
  const gr::StepPlan plan = gr::plan_step(face, f);
  CHECK(!plan.seek_s);
  CHECK(plan.lines.size() == 1 && plan.lines[0].what == gr::StepNote::near_end);
}

TEST(at_an_intermission_the_end_needs_ten_seconds_of_room) {
  gr::ViewerFace face;
  face.asks.finish = true;
  gr::StepFacts f = at_forty();
  f.times.playhead_s = 90;
  f.intermission = true;
  CHECK(!gr::plan_step(face, f).seek_s);
}

TEST(hops_go_one_highlight_at_a_time) {
  const std::vector<gr::Highlight> list{moment(50, "one"), moment(70, "two")};
  gr::ViewerFace face;
  face.asks.hops = 2;
  const gr::StepPlan plan = gr::plan_step(face, at_forty(list));
  CHECK(plan.seek_s == std::optional<double>(70));
  CHECK(plan.lines.size() == 2);
  CHECK(plan.lines[1].what == gr::StepNote::reached && plan.lines[1].text == "two");
}

TEST(a_hop_past_the_last_says_so_and_drops_the_rest) {
  const std::vector<gr::Highlight> list{moment(50, "one")};
  gr::ViewerFace face;
  face.asks.hops = 3;
  const gr::StepPlan plan = gr::plan_step(face, at_forty(list));
  CHECK(plan.seek_s == std::optional<double>(50));
  CHECK(plan.lines.back().what == gr::StepNote::none_ahead);
  CHECK(face.asks.hops == 0);
}

TEST(a_hop_back_with_nothing_before_says_so) {
  const std::vector<gr::Highlight> list{moment(50, "one")};
  gr::ViewerFace face;
  face.asks.hops = -1;
  const gr::StepPlan plan = gr::plan_step(face, at_forty(list));
  CHECK(!plan.seek_s);
  CHECK(plan.lines.size() == 1 && plan.lines[0].what == gr::StepNote::none_behind);
}

TEST(a_seek_keeps_the_bar_and_follows_the_quiet_setting) {
  gr::ViewerFace face;
  face.asks.seek_s = 20;
  face.settings.quiet_jumps = false;
  const gr::StepPlan plan = gr::plan_step(face, at_forty());
  CHECK(plan.show_passed);
  CHECK(face.bar_until == 7 + gr::kBarLingerS);
}

TEST(no_asks_no_seek) {
  gr::ViewerFace face;
  const gr::StepPlan plan = gr::plan_step(face, at_forty());
  CHECK(!plan.seek_s && plan.lines.empty());
}

TEST(a_seek_cut_short_by_an_intermission_pauses) {
  CHECK(gr::pause_after_seek(60, 59, true));
  CHECK(!gr::pause_after_seek(60, 59.6, true));
  CHECK(!gr::pause_after_seek(60, 30, false));
}

TEST(a_step_plays_wall_time_at_the_speed_unless_paused) {
  gr::ViewerFace face;
  face.settings.speed = 4;
  CHECK(gr::play_seconds(face, 0.5) == 2);
  face.paused = true;
  CHECK(gr::play_seconds(face, 0.5) == 0);
}

TEST(holding_at_the_end_pauses_and_keeps_the_bar_once) {
  gr::ViewerFace face;
  CHECK(!gr::hold_at_end(face, false, 3));
  CHECK(gr::hold_at_end(face, true, 3));
  CHECK(face.paused && face.bar_until == 3 + gr::kBarLingerS);
  CHECK(gr::hold_at_end(face, true, 9));
  CHECK(face.bar_until == 3 + gr::kBarLingerS);
}
