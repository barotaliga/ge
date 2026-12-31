// Tests: the marks a Quake II entity's effect bits leave in the world as the window draws them
// (games/shooters_edge/games/q2/client/q2_world_fx.cpp's q2_mark_fx, fed by
// client/demos/demo_fx.hpp's q2_missile): the mission packs' ion ripper's specks and light, the
// blue hyperblaster's blue light, the phalanx's plasma, the trap's glow over it, the tracker's dark
// strands, and spinning lights' red light turning ahead; the flags' columns beside them. And the
// BFG's burst: the wall its ball stopped short of burns, and one in the open air burns nothing.
//
// ge:summary Tests: Quake II's effect-bit marks (ion ripper, trap, tracker) drawn in the world
// ge:keywords test q2 ef_ionripper ef_trap ef_tracker ef_plasma ef_spinninglights mission-pack
// ge:keywords te_bfg_bigexplosion wall_ahead bfg burn
// ge:skill shooter testing
#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooters_edge/client/demos/demo_fx.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/games/q2/client/q2_missile.hpp"
#include "shooters_edge/games/q2/client/q2_temp_fx.hpp"
#include "shooters_edge/games/q2/client/q2_world_fx.hpp"
#include "shooters_edge/games/q2/defs/q2_look.hpp"

namespace {

namespace cl = shooters_edge::client;
constexpr double kU = ge::bsp::kUnitM;

struct Marked {
  cl::FxFrame out;
  bool known = false;
};

// An entity with `bits` that moved 64 units along x this frame, at time `t`.
Marked mark(uint32_t bits, double t = 0) {
  cl::FxState s;
  s.palette.assign(768, 128);
  cl::Missile m;
  Marked r;
  r.known = cl::q2_missile(static_cast<int>(bits), m);
  const double from[3] = {0, 0, 0}, to[3] = {64 * kU, 0, 0};
  if (r.known) cl::q2_mark_fx(s, m, true, from, to, t, r.out);
  return r;
}

bool near(double a, double b) { return std::abs(a - b) < 1e-9; }

bool lit(const Marked& m, double radius_u, double red, double green, double blue) {
  if (m.out.lights.size() != 1) return false;
  const auto& l = m.out.lights[0];
  const double level = radius_u / 128;
  return near(l.radius, radius_u * kU) && near(l.colour[0], red * level) &&
         near(l.colour[1], green * level) && near(l.colour[2], blue * level);
}

}  // namespace

TEST(the_reckonings_ion_ripper_and_blue_hyperblaster_and_phalanx_light_their_shots) {
  const Marked ion = mark(ge::classic::kSqIonRipper);
  CHECK(ion.known && !ion.out.births.empty());  // its specks along the way it flew
  CHECK(lit(ion, 100, 1, 0.5, 0.5));
  const Marked blue = mark(ge::classic::kSqBlueHyperblaster);
  CHECK(blue.known && blue.out.births.empty() && lit(blue, 200, 0, 0, 1));
  const Marked plasma = mark(ge::classic::kSqPlasma);
  CHECK(plasma.known && lit(plasma, 130, 1, 0.5, 0.5));
}

TEST(the_reckonings_trap_glows_over_it_with_a_flickering_light) {
  const Marked trap = mark(ge::classic::kSqTrap);
  CHECK(trap.known && !trap.out.births.empty());
  CHECK(trap.out.lights.size() == 1);
  if (trap.out.lights.empty()) return;
  const auto& l = trap.out.lights[0];
  CHECK(near(l.pos[0], 64 * kU) && near(l.pos[1], 32 * kU));  // 32 units over it
  CHECK(l.radius >= 100 * kU && l.radius < 200 * kU);
}

TEST(ground_zeros_tracker_leaves_dark_strands_and_darkens_the_room) {
  const Marked tracker = mark(ge::classic::kSqTracker);
  CHECK(tracker.known && !tracker.out.births.empty() && lit(tracker, 200, -1, -1, -1));
  const Marked shell = mark(ge::classic::kSqTrackerTrail);
  CHECK(shell.known && !shell.out.births.empty() && lit(shell, 155, -1, -1, -1));
  const Marked dark = mark(ge::classic::kSqTrackerTrail | ge::classic::kSqTracker);
  CHECK(dark.known && dark.out.births.empty() && dark.out.lights.size() == 1);
  CHECK(!dark.out.lights.empty() && dark.out.lights[0].colour[0] < 0);
}

TEST(spinning_lights_put_a_red_light_64_units_ahead_turning) {
  const Marked a = mark(ge::classic::kSqSpinningLights, 0);
  const Marked b = mark(ge::classic::kSqSpinningLights, 0.09);  // 45 degrees on at 500 a second
  CHECK(a.known && a.out.lights.size() == 1 && b.out.lights.size() == 1);
  if (a.out.lights.empty() || b.out.lights.empty()) return;
  const auto& la = a.out.lights[0];
  const auto& lb = b.out.lights[0];
  CHECK(near(std::hypot(la.pos[0] - 64 * kU, la.pos[2]), 64 * kU));
  CHECK(near(std::hypot(lb.pos[0] - 64 * kU, lb.pos[2]), 64 * kU));
  CHECK(!near(la.pos[2], lb.pos[2]));  // it turned
  CHECK(la.colour[0] > 0 && near(la.colour[1], 0) && near(la.colour[2], 0));
}

TEST(the_flags_and_the_tag_leave_their_columns_in_their_colours) {
  const Marked red = mark(ge::classic::kSqFlag1);
  CHECK(red.known && !red.out.births.empty() && lit(red, 225, 1, 0.1, 0.1));
  const Marked blue = mark(ge::classic::kSqFlag2);
  CHECK(blue.known && !blue.out.births.empty() && lit(blue, 225, 0.1, 0.1, 1));
}

// The rounds the walls took when the BFG's ball, flying along `dir` and last drawn at `seen`,
// bursts at `at` in the fixture's brick hall (512 by 384 units).
std::vector<cl::RoundHit> bfg_burst(cl::sh::Vec3f seen, cl::sh::Vec3f dir, cl::sh::Vec3f at) {
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(ge::bsp::write_bsp(ge::bsp::sample_fixture(), ge::bsp::Family::v29, &bytes, &error),
            error);
  const std::unique_ptr<cl::LoadedMap> map = cl::map_from_bytes(bytes, "halls", error);
  CHECK_MSG(map != nullptr, error);
  if (map == nullptr) return {};
  cl::FxScene scene;
  scene.map = map.get();
  cl::FxState state;
  state.on.hits = state.on.decals = true;
  cl::FxState::Flight ball;
  ball.at = seen;
  ball.dir = dir;
  state.flights_was[7] = ball;
  cl::Effect e;
  e.name = "te_bfg_bigexplosion";
  e.at = e.end = at;
  const double p[3] = {at.x * kU, at.z * kU, at.y * kU};
  const bool on_face = false;
  const cl::FxHit hit{scene, e, p, {128, 192, 46}, &map->bsp.map, nullptr, nullptr, &on_face};
  cl::FxFrame out;
  CHECK(cl::q2_effect(cl::FxStage::named, hit, state, 1.0, out));
  return out.strikes;
}

// A round into water throws up no drops in the modern look; the classic look's specks, a map's own
// larger splash and a round into slime keep theirs.
TEST(a_round_into_water_throws_up_no_drops_in_the_modern_look) {
  const auto specks = [](bool modern, int count, int colour) {
    cl::FxState s;
    s.palette.assign(768, 128);
    s.on.hits = modern;
    cl::Effect e;
    e.name = "sq_splash";
    e.way = {0, 0, 1};
    e.count = count;
    e.colour = colour;
    cl::FxFrame out;
    const double at[3] = {0, 0, 0};
    cl::q2_named_fx(s, e, at, false, 0, out);
    return out.births.size();
  };
  CHECK(specks(true, cl::kQ2ShotSplash, cl::kQ2WaterColour) == 0);
  CHECK(specks(false, cl::kQ2ShotSplash, cl::kQ2WaterColour) > 0);
  CHECK(specks(true, 32, cl::kQ2WaterColour) > 0);
  CHECK(specks(true, cl::kQ2ShotSplash, 0xd0) > 0);
}

TEST(the_bfgs_ball_burns_the_wall_it_stopped_short_of) {
  // It bursts a tenth of a second short of the north wall (y 384), drawn well behind that yet.
  const std::vector<cl::RoundHit> burnt = bfg_burst({300, 250, 60}, {0, 1, 0}, {300, 344, 60});
  CHECK(burnt.size() == 1);
  if (burnt.size() == 1) {
    CHECK(burnt[0].round.id == "round.great" && burnt[0].round.crater_m > 0);
    CHECK(std::abs(burnt[0].strike.at[2] - 384 * kU) < 1e-4);
    CHECK(burnt[0].strike.normal[2] < -0.99);
  }
  // In the middle of the hall, on a creature say: no wall in reach.
  CHECK(bfg_burst({300, 100, 60}, {0, 1, 0}, {300, 192, 60}).empty());
  // Another shot's flight across the hall says nothing of this one's way.
  CHECK(bfg_burst({100, 300, 60}, {1, 0, 0}, {300, 344, 60}).empty());
}
