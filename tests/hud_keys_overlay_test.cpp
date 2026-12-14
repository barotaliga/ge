// The keys overlay drawn (hud/keys_overlay.hpp): the cross and wide keys placed and lit, the
// other buttons wrapped, the path box's line and label, the height returned.
//
// ge:summary Tests the keys overlay drawn: key places, lighting, wrapping, path box, height
// ge:keywords keys-overlay key-cap wasd mouse-path test
// ge:skill replay
#include "hud/keys_overlay.hpp"

#include <string>
#include <vector>

#include "check.hpp"

using namespace ge;
using namespace ge::hud;

namespace {
constexpr float kSize = 50;  // a key; a gap of 6 and a step of 56

ui::DrawList canvas() {
  ui::DrawList out;
  out.begin(1280, 720);
  return out;
}

// The plain boxes in draw order (key caps, the plate, the centre mark), not the letters.
std::vector<ui::Box> boxes_of(const ui::DrawList& out) {
  std::vector<ui::Box> got;
  for (const ui::Cmd& c : out.cmds())
    if (c.kind == ui::CmdKind::box && c.box.image == nullptr) got.push_back(c.box);
  return got;
}

bool lit(const ui::Box& b, const Style& st) { return b.fill.stops[0].color.a == st.ink.a; }

KeysPicture moving_forward() {
  KeysPicture p;
  p.cross[0] = true;
  return p;
}
}  // namespace

TEST(the_forward_key_sits_one_step_right_of_the_corner) {
  ui::DrawList out = canvas();
  draw_keys(out, Style{}, {100, 100}, kSize, moving_forward());
  const ui::Box w = boxes_of(out)[0];
  CHECK(w.rect.x == 156 && w.rect.y == 100 && w.rect.w == kSize);
}

TEST(only_the_key_of_the_way_moved_is_lit) {
  ui::DrawList out = canvas();
  const Style st;
  draw_keys(out, st, {0, 0}, kSize, moving_forward());
  const std::vector<ui::Box> b = boxes_of(out);
  CHECK(lit(b[0], st));
  CHECK(!lit(b[2], st));
}

TEST(jump_and_fire_are_wide_and_follow_their_named_buttons) {
  KeysPicture p = moving_forward();
  p.fire = true;
  ui::DrawList out = canvas();
  const Style st;
  draw_keys(out, st, {0, 0}, kSize, p);
  const std::vector<ui::Box> b = boxes_of(out);
  CHECK(b[4].rect.y == 112 && b[4].rect.w == 78);
  CHECK(!lit(b[4], st) && lit(b[5], st));
  CHECK(b[5].rect.x == 84);
}

TEST(each_extra_key_adds_one_cap) {
  KeysPicture p = moving_forward();
  ui::DrawList bare = canvas();
  draw_keys(bare, Style{}, {0, 0}, kSize, p);
  p.extras = {{"USE", false}};
  ui::DrawList more = canvas();
  draw_keys(more, Style{}, {0, 0}, kSize, p);
  CHECK(boxes_of(more).size() == boxes_of(bare).size() + 1);
}

TEST(the_first_extra_row_starts_a_step_below_jump_and_fire) {
  KeysPicture p = moving_forward();
  p.extras = {{"DUCK", true}};
  ui::DrawList out = canvas();
  const Style st;
  draw_keys(out, st, {0, 0}, kSize, p);
  const ui::Box duck = boxes_of(out)[6];
  CHECK(duck.rect.y == 168 && lit(duck, st));
}

TEST(other_buttons_wrap_past_six_steps) {
  KeysPicture p = moving_forward();
  for (int n = 2; n < 12; ++n) p.extras.push_back({"b" + std::to_string(n), false});
  ui::DrawList out = canvas();
  draw_keys(out, Style{}, {0, 0}, kSize, p);
  const std::vector<ui::Box> b = boxes_of(out);
  CHECK(b[6].rect.y == 168);
  CHECK(b[12].rect.y == 224 && b[12].rect.x == 0);
}

TEST(the_height_is_the_box_or_the_rows_whichever_is_lower) {
  ui::DrawList out = canvas();
  CHECK(draw_keys(out, Style{}, {0, 40}, kSize, moving_forward()) == 168);
}

TEST(a_path_of_two_points_is_drawn_as_one_line) {
  KeysPicture p = moving_forward();
  p.trace = {{0, 0}, {4, -2}};
  ui::DrawList out = canvas();
  draw_keys(out, Style{}, {0, 0}, kSize, p);
  size_t segments = 0;
  for (const ui::Cmd& c : out.cmds()) segments += c.kind == ui::CmdKind::segment ? 1 : 0;
  CHECK(segments == 1);
}

// The letters drawn after the centre mark: the box's label.
size_t label_letters(const ui::DrawList& out) {
  size_t n = 0;
  for (const ui::Cmd& c : out.cmds()) {
    const bool plain = c.kind == ui::CmdKind::box && c.box.image == nullptr;
    n = plain ? 0 : n + 1;
  }
  return n;
}

TEST(the_box_reads_mouse_for_raw_counts_and_view_for_turns) {
  KeysPicture p = moving_forward();
  ui::DrawList view = canvas();
  draw_keys(view, Style{}, {0, 0}, kSize, p);
  p.trace_in_counts = true;
  ui::DrawList mouse = canvas();
  draw_keys(mouse, Style{}, {0, 0}, kSize, p);
  CHECK(label_letters(view) == 4);
  CHECK(label_letters(mouse) == 5);
}
