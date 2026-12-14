// The watcher's screen for a TV playlist (engine/tv/air_viewer_screen.hpp): the scale and the
// buttons' places, the keys and the pointer on the strip, the page and the panel, and what is
// drawn.
//
// ge:summary Tests: a TV playlist's screen: scale, buttons, keys and clicks, page, panel, drawing
// ge:keywords test tv playlist viewer screen keys draw
// ge:skill replay testing
// ge:test tests/tv_air_viewer_screen_test.cpp
#include <array>
#include <string>

#include "check.hpp"
#include "tv/air_viewer_screen.hpp"

namespace gt = ge::tv;

namespace {

gt::AirViewer tuned_viewer(bool with_shelf) {
  gt::AirViewer v;
  for (char c : std::string("abc")) {
    gt::PlaylistEntry e;
    e.sha256 = std::string(64, c);
    e.title = std::string("match ") + c;
    e.length_ms = 60000;
    v.node.air.entries.push_back(e);
  }
  if (with_shelf) {
    gt::NamedPlaylist p;
    p.id = "best";
    p.title = "The best";
    p.list.entries = v.node.air.entries;
    v.node.shelf.push_back(p);
  }
  v.play.order = {0, 1, 2};
  v.play.playing = 0;
  return v;
}

bool hands(gt::AirViewer& v, std::initializer_list<uint16_t> keys, double now = 10) {
  const std::vector<uint16_t> list(keys);
  const gt::AirScreen g = gt::air_screen(v, 1280, 720);
  return gt::air_hands(v, g, {.x = -1, .y = -1, .button = false, .keys = list}, now, 0);
}

}  // namespace

TEST(the_screen_scales_with_its_height_and_lays_buttons_from_the_right) {
  const gt::AirViewer v = tuned_viewer(true);
  const gt::AirScreen small = gt::air_screen(v, 1280, 300);
  const gt::AirScreen big = gt::air_screen(v, 2560, 1440);
  CHECK(small.s > 0.59f && small.s < 0.61f && big.s == 2.0f && big.pad == 20.0f);
  using B = gt::AirButton;
  CHECK(big.at(B::page).right() < big.strip.right() &&
        big.at(B::panel).right() < big.at(B::page).x);
  CHECK(big.at(B::prev).right() < big.at(B::next).x && big.title_left < big.title_right);
  CHECK(big.panel.shown == 3 && big.page.shown == 2);
}

TEST(the_page_and_the_panel_open_by_their_keys_and_pick_rows) {
  gt::AirViewer v = tuned_viewer(true);
  CHECK(hands(v, {0x04}) && v.overlay.page && v.overlay.page_row == 0);  // A
  CHECK(hands(v, {0x51}) && v.overlay.page_row == 1);               // Down: the page keeps the keys
  CHECK(!hands(v, {0x28}) && !v.overlay.page && v.play.list == 0);  // Enter picks and closes
  gt::AirViewer w = tuned_viewer(false);
  CHECK(!hands(w, {0x04}) && !w.overlay.page);  // no shelf: no page
  CHECK(hands(w, {0x2B}) && w.overlay.panel);   // Tab
  hands(w, {0x51});
  hands(w, {0x51});
  CHECK(hands(w, {0x28}) && w.play.wanted == 2 && !w.overlay.panel);
}

TEST(next_prev_shuffle_and_live_by_key) {
  gt::AirViewer v = tuned_viewer(false);
  hands(v, {0x37});  // period
  CHECK(v.play.wanted == 1);
  hands(v, {0x16});  // S
  CHECK(v.play.shuffled);
  v.play.wanted = -1;
  hands(v, {0x05});  // B: not live, so back to live
  CHECK(v.play.wanted_live);
  CHECK(v.overlay.strip_until_s == 14.0);
}

TEST(a_click_on_a_button_acts_once_per_press) {
  gt::AirViewer v = tuned_viewer(false);
  const gt::AirScreen g = gt::air_screen(v, 1280, 720);
  const float x = g.at(gt::AirButton::next).x + 2, y = g.at(gt::AirButton::next).y + 2;
  gt::air_hands(v, g, {.x = x, .y = y, .button = true, .keys = {}}, 1, 0);
  CHECK(v.play.wanted == 1);
  v.play.wanted = -1;
  gt::air_hands(v, g, {.x = x, .y = y, .button = true, .keys = {}}, 1, 0);  // still held
  CHECK(v.play.wanted == -1);
}

TEST(the_strip_draws_while_held_and_the_badge_after) {
  gt::AirViewer v = tuned_viewer(true);
  const gt::AirScreen g = gt::air_screen(v, 1280, 720);
  ge::ui::DrawList shown;
  shown.begin(1280, 720);
  v.overlay.strip_until_s = 5;
  gt::air_draw(shown, v, g, 1, 0);
  ge::ui::DrawList badge;
  badge.begin(1280, 720);
  gt::air_draw(badge, v, g, 9, 0);
  CHECK(shown.size() > 8 && badge.size() == 2);  // the badge: its plate and its word
  v.overlay.page = true;
  ge::ui::DrawList page;
  page.begin(1280, 720);
  gt::air_draw(page, v, g, 9, 0);
  CHECK(page.size() > shown.size());
}
