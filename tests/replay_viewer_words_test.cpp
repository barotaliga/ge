// The viewer's words (engine/replay/viewer_words.hpp): the console words and settings over the
// face, the highlight list, the bar's title and the overlay clock and its place.
//
// ge:summary Tests: viewer console words, settings, highlight lines, title, clock
// ge:keywords test replay viewer words console demo_seek demo_jump marks_listed overlay_clock
// ge:skill replay testing
// ge:test tests/replay_viewer_words_test.cpp
#include <string>
#include <vector>

#include "check.hpp"
#include "console/console.hpp"
#include "replay/viewer_words.hpp"

namespace gr = ge::replay;

namespace {

struct Desk {
  ge::console::Console con;
  gr::ViewerFace face;
  int told = -99;
  Desk() {
    gr::ViewerHooks hooks;
    hooks.watched = [this](int slot) { told = slot; };
    hooks.highlights = [](bool all) {
      std::vector<gr::Highlight> list;
      if (all) list.push_back(gr::highlight_at(65, 1, 2, "two kills"));
      return list;
    };
    hooks.name_of = [](int slot) { return "p" + std::to_string(slot); };
    gr::add_viewer_words(con, face, hooks);
  }
  std::string said(const std::string& line) {
    const size_t before = con.output().size();
    con.run_now(line);
    return con.output().size() > before ? con.output().back() : std::string{};
  }
};

}  // namespace

TEST(the_viewers_settings_are_saved_as_the_players) {
  Desk d, next;
  d.con.execute("demo_bar 2; demo_skip_back 7; demo_skip_forward 20");
  next.con.execute(d.con.save_text());
  CHECK(next.face.settings.bar == 2);
  CHECK(next.face.settings.skip.back_s == 7 && next.face.settings.skip.ahead_s == 20);
}

TEST(speed_is_held_to_twenty_and_said) {
  Desk d;
  CHECK(d.said("demo_speed 50") == "Playback speed 20.");
  CHECK(d.face.settings.speed == 20);
}

TEST(track_tells_the_game_and_names_the_lowest_slot) {
  Desk d;
  d.said("demo_track 3");
  CHECK(d.told == 3 && d.face.settings.watched == 3);
  CHECK(d.said("demo_track -1") == "Following the lowest slot playing.");
}

TEST(pause_toggles_bare_and_is_quiet_when_nothing_changes) {
  Desk d;
  CHECK(d.said("demo_pause") == "Paused.");
  CHECK(d.said("demo_pause 1").empty());
  CHECK(d.said("demo_pause 0") == "Playing.");
}

TEST(seek_reads_a_time_or_says_how_to_write_one) {
  Desk d;
  d.said("demo_seek 1:30");
  CHECK(d.face.asks.seek_s == 90);
  CHECK(!d.said("demo_seek soon").empty());
}

TEST(jump_with_a_sign_skips_and_without_seeks) {
  Desk d;
  d.said("demo_jump +0:30");
  d.said("demo_jump -10");
  CHECK(d.face.asks.skip_s == 20);
  d.said("demo_jump 2:00");
  CHECK(d.face.asks.seek_s == 120);
}

TEST(jump_takes_at_most_one_colon) {
  Desk d;
  CHECK(!d.said("demo_jump 1:00:00").empty());
  CHECK(d.face.asks.seek_s < 0);
}

TEST(skip_next_prev_and_end_leave_asks) {
  Desk d;
  d.said("demo_skip -4");
  d.said("demo_next");
  d.said("demo_next");
  d.said("demo_prev");
  d.said("demo_jump_end");
  CHECK(d.face.asks.skip_s == -4);
  CHECK(d.face.asks.hops == 1);
  CHECK(d.face.asks.finish);
}

TEST(the_settings_write_the_faces_fields) {
  Desk d;
  d.said("demo_skip_forward 30");
  d.said("demo_bar 2");
  d.said("demo_jump_skip_messages 0");
  CHECK(d.face.settings.skip.ahead_s == 30);
  CHECK(d.face.settings.bar == 2);
  CHECK(!d.face.settings.quiet_jumps);
}

TEST(highlights_list_everyones_unnumbered) {
  Desk d;
  CHECK(d.said("demo_highlights all") == "1:05  p2  two kills");
}

TEST(an_empty_list_says_none_were_found) {
  Desk d;
  CHECK(!d.said("demo_highlights").empty());
}

TEST(the_followed_players_list_is_numbered_from_one) {
  const std::vector<gr::Highlight> list{gr::highlight_at(3, 1, 0, "a"),
                                        gr::highlight_at(9, 1, 0, "b")};
  const auto lines = gr::marks_listed(list, true, [](int) { return std::string("me"); });
  CHECK(lines.size() == 2);
  CHECK(lines[1] == "2  0:09  me  b");
}

TEST(the_title_names_the_followed_player_unless_its_their_own) {
  CHECK(gr::bar_title(false, "ann", "dm2", 3) == "ann  \xC2\xB7  dm2  \xC2\xB7  3 highlights");
  CHECK(gr::bar_title(true, "ann", "dm2", 1) == "dm2  \xC2\xB7  1 highlight");
}

TEST(the_overlay_clock_wraps_its_hours_and_floors_at_zero) {
  CHECK(gr::overlay_clock(3723.9) == "01:02:03");
  CHECK(gr::overlay_clock(100 * 3600 + 5) == "00:00:05");
  CHECK(gr::overlay_clock(-4) == "00:00:00");
}

TEST(the_overlay_clock_counts_cells_from_either_side) {
  const ge::ui::Rect safe{10, 20, 600, 400};
  const ge::ui::Vec2 left = gr::overlay_clock_at(safe, 380, 10, 1, 2, 50);
  CHECK(left.x == 23 && left.y == 46);
  const ge::ui::Vec2 right = gr::overlay_clock_at(safe, 380, 10, -1, -1, 50);
  CHECK(right.x == 610 - 13 - 50 && right.y == 380 - 13);
}

TEST(the_clock_and_the_keys_over_a_recording_are_the_viewers_settings) {
  Desk d;
  CHECK(d.face.settings.clock == 0 && d.face.settings.keys == 0);
  d.con.run_now("demo_clock 2");
  d.con.run_now("demo_keys 1");
  CHECK(d.face.settings.clock == 2 && d.face.settings.keys == 1);
  CHECK(gr::overlay_clock(221) == "00:03:41");
}
