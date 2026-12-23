// Lamp glows (engine/render/glows.hpp): the size law far and near and through a scope; the body's
// box against the line; the reach and the cone; the fades, whatever the frame's length, turned in
// their middle with no jump; a lamp switched on and off, softly or at once; a cut, a pause, a clock
// that goes back; the budget's turns; a lamp that shines one way; and the sprites, which cover the
// share the law gives.
//
// ge:summary Tests for lamp glows: size, sight, fades, the budget's turns, beams, the sprites
// ge:keywords test render glow lamp fade occlusion budget beam scope update_glows
// ge:skill render testing
#include <cmath>
#include <string>
#include <vector>

#include "check.hpp"
#include "render/glows.hpp"

namespace {

using namespace ge::render;

constexpr double kAspect = 16.0 / 9;

// An eye at (3, 2, -5) looking along +z.
FrameView eye_view() {
  FrameView v;
  v.eye[0] = 3;
  v.eye[1] = 2;
  v.eye[2] = -5;
  v.fov_y = 1.0;
  return v;
}

Glow lamp_at(uint64_t key, double right, double up, double ahead) {
  Glow g;
  g.key = key;
  g.position[0] = 3 + right;
  g.position[1] = 2 + up;
  g.position[2] = -5 + ahead;
  return g;
}

// The world's line test of these tests: a switch, and how often it was asked.
struct Wall {
  bool open = true;
  mutable int asked = 0;
};
bool wall_clear(const void* ctx, const double*, const double*) {
  const Wall& w = *static_cast<const Wall*>(ctx);
  ++w.asked;
  return w.open;
}

float strength_of(const Glows& g, uint64_t key) {
  for (const KnownGlow& k : g.known) {
    if (k.lamp.key == key) return k.strength;
  }
  return -1;
}

bool close(double a, double b, double by = 1e-5) { return std::fabs(a - b) < by; }

// A set, one lamp 10 m ahead and a wall that opens and shuts.
struct Stage {
  Glows glows;
  GlowLaw law;
  Wall wall;
  GlowSight sight{&wall, wall_clear, {}};
  std::vector<Glow> lamps{lamp_at(7, 0, 0, 10)};
  double t = 0;
  Stage() {
    reset_glows(glows);
    law.up_s = 0.2f;
    law.down_s = 0.4f;
  }
  float step(double dt, bool cut = false) {
    t += dt;
    update_glows(glows, {eye_view(), kAspect, t, cut}, law, sight, lamps);
    return strength_of(glows, 7);
  }
};

}  // namespace

TEST(a_glow_keeps_its_own_part_far_away_and_swells_close_by) {
  GlowLaw law;
  law.steady = 0.1f;
  law.shrink_m = 0.5f;
  CHECK(close(glow_share(law, 1, 5), 0.2));
  CHECK(close(glow_share(law, 2, 5), 0.3));  // only the lamp's own part grows with its size
  CHECK(close(glow_share(law, 1, 1e6), 0.1));
  CHECK(glow_share(law, 1, 0) == 0 && glow_share(law, 1, -4) == 0);
}

TEST(a_line_meets_a_box_or_passes_it) {
  // A crate 2 m wide, 1 m high and 4 m deep about (10, 5, 0), and lines past and through it.
  const GlowBody crate{{10, 5, 0}, {1, 0.5, 2}};
  struct Line {
    double start[3], end[3];
    bool meets;
    const char* what;
  };
  const Line lines[] = {
      {{8, 5, -3.5}, {9.5, 5, 3.5}, true, "slanting through a side"},
      {{8, 5, 0}, {10, 5, 4.5}, false, "round a corner, within the span of every face"},
      {{10, 4, 0}, {10, 9, 0}, true, "straight up through it"},
      {{10, 5, 0}, {10.2, 5.1, 1}, true, "wholly inside"},
      {{10, 5.6, -9}, {10, 5.6, 9}, false, "level, just over the lid"},
      {{4, 5, 0}, {8.9, 5, 0}, false, "ending short of it"},
      {{11, 0, 2}, {11, 9, 2}, true, "up along an edge"},
      {{8.5, 5.2, 0}, {10.5, 7, 0}, false, "over the lid's edge, climbing"},
  };
  for (const Line& l : lines) {
    CHECK_MSG(glow_body_hides(crate, l.start, l.end) == l.meets, l.what);
    CHECK_MSG(glow_body_hides(crate, l.end, l.start) == l.meets, l.what);
  }
}

TEST(a_fade_runs_straight_in_time_whatever_the_frames) {
  for (const int fps : {100, 20}) {
    Stage s;
    const double dt = 1.0 / fps;
    // The strength after `tenths` of a second more.
    auto wait = [&](int tenths) {
      float f = 0;
      for (int i = 0; i < tenths * fps / 10; ++i) f = s.step(dt);
      return f;
    };
    CHECK(s.step(dt) == 1.0f);  // the set's first frame shows it as it is
    s.wall.open = false;
    CHECK(s.step(dt) == 1.0f);  // the frame that notices
    const float down = wait(1);
    CHECK_MSG(close(down, 0.75), std::to_string(down));
    CHECK(wait(4) == 0.0f);
    s.wall.open = true;
    CHECK(s.step(dt) == 0.0f);
    const float up = wait(1);
    CHECK_MSG(close(up, 0.5), std::to_string(up));
  }
}

TEST(a_fade_turned_in_its_middle_goes_on_from_there) {
  Stage s;
  s.step(0.05);
  s.wall.open = false;
  s.step(0.05);
  float last = s.step(0.1);
  CHECK(close(last, 0.75));
  s.wall.open = true;
  CHECK(close(s.step(0.05), 0.75));
  CHECK(close(s.step(0.025), 0.875));
}

TEST(a_cut_and_a_clock_gone_back_show_it_as_it_is_and_a_pause_holds) {
  Stage s;
  s.step(0.05);
  s.wall.open = false;
  CHECK(s.step(0.05, true) == 0.0f);
  s.wall.open = true;
  s.step(0.05);
  const float held = s.step(0.05);
  CHECK(held > 0 && held < 1);
  CHECK(s.step(0) == held);
  CHECK(s.step(-0.1) == 1.0f);
}

TEST(out_of_reach_and_outside_the_cone_no_line_is_drawn) {
  Stage s;
  s.law.reach_m = 20;
  s.lamps = {lamp_at(1, 0, 0, 25), lamp_at(2, 0, 0, -5), lamp_at(3, 15, 0, 5),
             lamp_at(7, 2, 0, 10)};
  CHECK(s.step(0.05) == 1.0f);
  CHECK(s.wall.asked == 1 && s.glows.lines == 1);
  CHECK(strength_of(s.glows, 1) == 0 && strength_of(s.glows, 2) == 0);
  CHECK(strength_of(s.glows, 3) == 0);
  // A narrower cone of the game's own leaves the fourth out as well.
  s.law.cone_rad = 0.1f;
  s.step(0.05);
  CHECK(s.wall.asked == 1);
}

TEST(a_lamp_switched_fades_unless_the_list_is_taken_as_it_is) {
  Stage soft, sudden;
  sudden.law.sudden = true;
  for (Stage* s : {&soft, &sudden}) {
    const std::vector<Glow> lit = s->lamps;
    s->lamps.clear();
    s->step(0.05);
    s->lamps = lit;
    const float on = s->step(0.05);
    CHECK(on == (s == &sudden ? 1.0f : 0.0f));
    for (int i = 0; i < 6; ++i) s->step(0.05);
    CHECK(strength_of(s->glows, 7) == 1.0f);
    s->lamps.clear();
    s->step(0.05);
    s->step(0.05);
    std::vector<SpriteDraw> out;
    glow_sprites(s->glows, {eye_view(), kAspect}, {0, 64, 1}, out);
    CHECK(out.size() == (s == &sudden ? 0u : 1u));
  }
}

TEST(a_sudden_list_brings_a_hidden_lamp_back_hidden) {
  Stage s;
  s.law.sudden = true;
  s.wall.open = false;
  CHECK(s.step(0.05) == 0.0f);
  const std::vector<Glow> lit = s.lamps;
  s.lamps.clear();
  s.step(0.05);
  s.lamps = lit;
  s.wall.open = true;
  CHECK(s.step(0.05) == 0.0f);  // it was hidden when it left, so it fades in
  CHECK(close(s.step(0.1), 0.5));
}

TEST(the_budget_takes_turns_and_a_lamp_that_waits_stays_as_it_was) {
  Stage s;
  s.law.lines = 4;
  s.lamps.clear();
  for (uint64_t i = 0; i < 12; ++i) s.lamps.push_back(lamp_at(i, 0, 0, 20 - double(i)));
  // The first frame's lines go to the four nearest.
  s.step(0.05);
  CHECK(s.glows.lines == 4 && s.glows.waiting == 8);
  for (uint64_t i = 0; i < 12; ++i) CHECK(strength_of(s.glows, i) == (i >= 8 ? 1.0f : 0.0f));
  // In three frames everyone has had one, and nobody goes out meanwhile.
  for (int f = 0; f < 10; ++f) {
    s.step(0.05);
    for (uint64_t i = 8; i < 12; ++i) CHECK(strength_of(s.glows, i) == 1.0f);
  }
  for (uint64_t i = 0; i < 12; ++i) CHECK(strength_of(s.glows, i) == 1.0f);
  CHECK(s.wall.asked == 44);
  // And in three frames every one of them knows the wall has shut.
  s.wall.open = false;
  for (int f = 0; f < 12; ++f) s.step(0.05);
  for (uint64_t i = 0; i < 12; ++i) CHECK(strength_of(s.glows, i) == 0.0f);
}

TEST(a_full_set_forgets_the_lamp_longest_off_the_list) {
  Stage s;
  s.lamps.clear();
  for (uint64_t i = 0; i < kMaxGlows; ++i) s.lamps.push_back(lamp_at(i + 100, 0, 0, 10));
  s.step(0.05);
  s.lamps = {lamp_at(7, 0, 0, 10)};
  s.step(0.05);
  CHECK(s.glows.known.size() == kMaxGlows && strength_of(s.glows, 7) >= 0);
  CHECK(s.glows.known.front().lamp.key == 7);
}

TEST(a_beam_glares_at_the_eye_it_points_at) {
  Stage s;
  s.law.steady = 0.1f;
  s.law.shrink_m = 0;
  Glow g = lamp_at(7, 0, 0, 10);
  g.beam[2] = -1;  // straight at the eye
  g.beam_rad = 0.5f;
  s.lamps = {g};
  s.step(0.05);
  CHECK(close(s.glows.known[0].share, 0.1));
  s.lamps[0].beam_whole_m = 5;  // twice as far as it is whole at
  s.step(0.05);
  CHECK(close(s.glows.known[0].share, 0.05));
  s.lamps[0].beam_whole_m = 0;
  s.lamps[0].beam[0] = static_cast<float>(std::sin(0.25));
  s.lamps[0].beam[2] = static_cast<float>(-std::cos(0.25));
  s.step(0.05);
  CHECK(close(s.glows.known[0].share, 0.05));
  s.lamps[0].beam[2] = 1;  // away from it: hidden, with no line drawn
  s.lamps[0].beam[0] = 0;
  s.step(0.05);
  CHECK(s.glows.lines == 0 && !s.glows.known[0].seen);
}

TEST(a_body_hides_a_lamp_unless_the_lamp_says_not) {
  Stage s;
  const GlowBody b{{3, 2, -0.75}, {0.4, 1, 0.25}};
  s.sight.bodies = {&b, 1};
  s.lamps.push_back(lamp_at(8, 0, 0, 10));
  s.lamps[1].past_bodies = true;
  CHECK(s.step(0.05) == 0.0f && strength_of(s.glows, 8) == 1.0f);
}

TEST(a_lamp_the_game_calls_hidden_fades_with_no_line_drawn) {
  Stage s;
  s.law.sudden = true;
  CHECK(s.step(0.05) == 1.0f && s.wall.asked == 1);
  s.lamps[0].hidden = true;
  s.step(0.05);
  CHECK(close(s.step(0.1), 0.75) && s.wall.asked == 1);
}

TEST(the_sprite_covers_the_laws_share_of_the_picture_at_any_view) {
  Stage s;
  s.law.steady = 0.1f;
  s.law.shrink_m = 0.5f;
  s.lamps = {lamp_at(7, 1, 0.5, 10)};
  s.lamps[0].colour[1] = 0.5f;
  s.step(0.05);
  for (const double fov : {1.0, 0.2}) {
    FrameView v = eye_view();
    v.fov_y = fov;
    std::vector<SpriteDraw> out;
    glow_sprites(s.glows, {v, kAspect}, {3, 64, 2}, out);
    CHECK(out.size() == 1);
    const SpriteDraw& d = out[0];
    const double across = 2 * std::tan(fov / 2) * kAspect * 10;  // the picture's width there, m
    CHECK_MSG(close(d.scale * 64 / across, 0.15), std::to_string(d.scale * 64 / across));
    CHECK(d.frame == 3 && d.on_top && !d.hazed && d.blend == SpriteBlend::add);
    CHECK(d.colour[1] == 0.5f && d.colour[3] == 1.0f && d.glow == 2 && d.outdoor == 0);
    CHECK(d.facing == SpriteFacing::parallel && d.position[0] == 4);
  }
}
