// A STRIKE'S RECORD held to what its surface and round say (render/strike.hpp), and a thrown
// piece's flight to the ground: metal dents and sparks where stone spalls and throws, a graze
// draws the crater out and leaves no nail, nothing glows or sparks under water, the ring's record
// is the same for the same hit, and no piece passes through the floor.
//
// ge:summary Test: a strike's record by surface, round, angle and water; a piece's flight
// ge:keywords test render strike record crater nail graze wet flight lamps
// ge:skill render testing
#include "render/strike.hpp"

#include <array>
#include <bit>
#include <cmath>

#include "check.hpp"
#include "render/explosion.hpp"
#include "render/lights.hpp"
#include "render/view.hpp"

using namespace ge::render;

namespace {

Strike hit(const char* surface, const char* round, uint32_t seed = 5) {
  Strike s;
  s.normal[0] = 0;
  s.normal[1] = 0;
  s.normal[2] = -1;
  s.dir[0] = 0;
  s.dir[1] = 0;
  s.dir[2] = 1;
  s.surface = strike_surface(surface);
  s.round = strike_round(round);
  s.seed = seed;
  return s;
}

}  // namespace

TEST(a_surface_and_round_make_their_record) {
  CHECK(strike_surface("sky") == nullptr);
  CHECK(strike_surface("liquid") == nullptr);
  CHECK(strike_surface("something new")->id == "stone");
  CHECK(strike_round("round.none") == nullptr);

  const GpuStrike stone = strike_record(hit("stone", "round.nail"), 0);
  const GpuStrike metal = strike_record(hit("metal", "round.nail"), 0);
  CHECK(metal.radius < stone.radius);
  CHECK(metal.sparks > stone.sparks);
  CHECK(metal.chips < stone.chips);
  CHECK(metal.powder < stone.powder);

  // The same hit, the same bits.
  const GpuStrike again = strike_record(hit("stone", "round.nail"), 0);
  using Bits = std::array<uint32_t, sizeof(GpuStrike) / 4>;
  CHECK(std::bit_cast<Bits>(again) == std::bit_cast<Bits>(stone));

  // A nail always stands in wood hit square, never where it glances off.
  CHECK(strike_record(hit("wood", "round.nail"), 0).nail_m > 0);
  CHECK(strike_record(hit("wood", "round.pellet"), 0).nail_m == 0);
  Strike graze = hit("wood", "round.nail");
  graze.surface = strike_surface("stone");
  graze.dir[0] = 0.98;
  graze.dir[2] = 0.199;
  const GpuStrike g = strike_record(graze, 0);
  CHECK(g.nail_m == 0);
  CHECK(g.furrow == 1.8f);
  CHECK(strike_record(hit("stone", "round.nail"), 0).furrow == 1.0f);

  Strike wet = hit("metal", "round.nail");
  wet.wet = true;
  const GpuStrike w = strike_record(wet, 0);
  CHECK(w.sparks == 0);
  CHECK(w.heat_k == 0);
  CHECK((w.kind & kStrikeWet) != 0);
}

TEST(no_strike_asks_for_more_than_a_draw_holds) {
  // More than one draw holds is never asked for.
  for (const StrikeSurface& f : strike_surfaces()) {
    for (const StrikeRound& r : strike_rounds()) {
      Strike s = hit("stone", "round.nail");
      s.surface = &f;
      s.round = &r;
      const GpuStrike k = strike_record(s, 0);
      CHECK(k.chips <= float{kStrikeChips});
      CHECK(k.sparks <= static_cast<float>(r.cut_m > 0 ? kStrikeSawSparks : kStrikeSparks));
      CHECK(k.radius > 0);
      CHECK(k.depth > 0);
    }
  }
}

TEST(a_blade_cuts_a_line_and_stays_in_it) {
  Strike s = hit("stone", "round.saw");
  s.dir[0] = 1;
  s.dir[2] = 0;
  s.born_s = 2;
  const GpuStrike stone = strike_record(s, 0);
  CHECK((stone.kind & kStrikeCut) != 0);
  CHECK(std::abs(stone.radius * stone.furrow - 0.1f) < 1e-6f);  // 20 cm long
  CHECK(stone.heat_k == 0);
  CHECK(stone.chips > 0);
  CHECK(stone.glow[0] == 2.0f);
  s.surface = strike_surface("metal");
  const GpuStrike metal = strike_record(s, 0);
  CHECK(metal.sparks == float{kStrikeSawSparks});
  CHECK(metal.heat_k > 0);
  CHECK(metal.powder == 0);
  s.wet = true;
  CHECK(strike_record(s, 0).sparks == 0);
  s.wet = false;

  // The same cut while it stays within a finger of the line and half a length along it.
  const auto moved = [&](double x, double y, double z = 0) {
    Strike t = s;
    t.at[0] = x;
    t.at[1] = y;
    t.at[2] = z;
    return strike_same_cut(metal, strike_record(t, 0));
  };
  CHECK(moved(0.03, 0.01));
  CHECK(!moved(0.06, 0));
  CHECK(!moved(0, 0.04));
  CHECK(!moved(0, 0, 0.1));
  CHECK(!strike_same_cut(stone, metal));
  GpuStrike held = metal;
  held.kind |= kStrikeCutHeld;
  CHECK(!strike_same_cut(held, metal));
}

TEST(the_lamps_round_a_hit_turn_its_light) {
  // The lamps: one to the right lights the face and turns the light its way; one behind does not.
  Strike lit = hit("stone", "round.nail");
  for (float& c : lit.light) c = 0.1f;
  LocalLight lamp;
  lamp.position[0] = 2;
  lamp.position[2] = -1;
  lamp.candela = 500;
  Strike behind = lit;
  strike_lamps(lit, {&lamp, 1}, 100, 0);
  CHECK(lit.light[0] > 0.1f);
  CHECK(lit.toward[0] > 0.5f);
  lamp.position[2] = 1;
  strike_lamps(behind, {&lamp, 1}, 100, 0);
  CHECK(behind.light[0] == 0.1f);
}

TEST(only_what_the_screen_can_hold_is_drawn) {
  // A wall 5 m ahead of an eye looking along +z, its face toward the eye.
  FrameView view;
  const double eye[3] = {0, 0, 0};
  const CameraMatrices m = camera_matrices(view, 16.0 / 9);
  const float pixel = 0.001f;
  const auto at = [](double x, double y, double z, const char* round = "round.nail") {
    Strike s = hit("wood", round);
    s.at[0] = x;
    s.at[1] = y;
    s.at[2] = z;
    return strike_record(s, 0);
  };
  CHECK(strike_in_view(at(0, 0, 5), m, eye, pixel));
  CHECK(strike_nail_in_view(at(0, 0, 5), m, eye));
  CHECK(!strike_in_view(at(0, 0, -5), m, eye, pixel));  // behind the eye
  CHECK(!strike_nail_in_view(at(0, 0, -5), m, eye));
  CHECK(!strike_in_view(at(60, 0, 5), m, eye, pixel));  // off to the side
  CHECK(!strike_in_view(at(0, 0, 5), m, eye, 1.0f));    // under a pixel
  CHECK(!strike_nail_in_view(at(0, 0, 5, "round.pellet"), m, eye));
  GpuStrike turned = at(0, 0, 5);
  turned.normal[2] = 1;
  CHECK(!strike_in_view(turned, m, eye, pixel));  // the wall's other side

  // One whose middle is just off the screen still shows its surround.
  const double edge = 5 * std::tan(view.fov_y / 2);
  const GpuStrike by = at(0, edge + 0.01, 5);
  CHECK(strike_in_view(by, m, eye, pixel));
  CHECK(!strike_in_view(at(0, edge + 1, 5), m, eye, pixel));
}

TEST(a_blast_leaves_a_sooted_crater_of_its_looks_size) {
  Blast b;
  b.at[0] = 3;
  b.normal[0] = 1;
  b.normal[1] = 0;
  b.on_surface = true;
  b.born_s = 5;
  b.seed = 9;
  Strike s;
  s.surface = strike_surface("stone");
  CHECK(strike_blast(b, s));
  CHECK(s.at[0] == 3 && s.dir[0] == -1 && s.born_s == 5);
  const GpuStrike one = strike_record(s, 0);
  CHECK((one.kind >> kStrikeSootAt) > 200);
  CHECK(one.heat_k == 0);  // stone is not heated by a moment of fire; steel is
  s.surface = strike_surface("metal");
  CHECK(strike_record(s, 0).heat_k > 0);
  s.surface = strike_surface("stone");
  b.scale = 2;
  CHECK(strike_blast(b, s));
  CHECK(std::fabs(strike_record(s, 0).radius - 2 * one.radius) < 1e-4f);
  // Less soot under water; none from a round that is no blast; no mark from one in the open air.
  s.wet = true;
  CHECK((strike_record(s, 0).kind >> kStrikeSootAt) < 100);
  s.round = strike_round("round.nail");
  CHECK((strike_record(s, 0).kind >> kStrikeSootAt) == 0);
  b.on_surface = false;
  CHECK(!strike_blast(b, s));
}

TEST(a_thrown_piece_lies_on_the_floor) {
  // A piece falls, hops and lies on the floor, never under it.
  const std::array<float, 3> p0{0, 1, 0}, v{1, 2, 0};
  std::array<float, 3> p{};
  float last_x = 0;
  for (int k = 0; k <= 300; ++k) {
    const bool moves = strike_flight(p0.data(), v.data(), 0.01f * static_cast<float>(k), 9.81f, 0,
                                     0.35f, p.data());
    CHECK(p[1] >= -1e-4f);
    CHECK(p[0] >= last_x);
    last_x = p[0];
    if (k == 300) {
      CHECK(!moves);
      CHECK(p[1] == 0);
    }
  }
}
