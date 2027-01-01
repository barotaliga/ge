// WHAT A SHOT LEAVES IN THE AIR (client/effects/world_fx_trails.cpp, world_fx_orbs.cpp): which
// strand each missile lays and which ball of light each glowing shot flies as, a line cut at the
// water's surface, one round in three leaving its line, the wisp of a barrel just fired, and the
// lightning's bolt that lands on a wall or ends in the air.
//
// ge:summary Tests: missiles' strands and orbs, rounds' lines, a barrel's wisp, where a bolt lands
// ge:keywords test trails strand orb missile_strand missile_orb trail_line round_line barrel_wisp
// ge:keywords land_bolt fly_orb
// ge:skill render shooter testing
#include <algorithm>
#include <cmath>
#include <memory>
#include <string>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooters_edge/client/demos/demo_fx.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/effects/world_fx_internal.hpp"
#include "shooters_edge/client/held/fuse.hpp"
#include "shooters_edge/client/listen/listen.hpp"

namespace cl = shooters_edge::client;
namespace br = ge::bsp;
namespace sh = ge::shooter;

namespace {

// The fixture halls: a brick hall 512 by 384 units, 256 high.
struct Stage {
  std::unique_ptr<cl::LoadedMap> map;
  cl::FxScene scene;
  cl::FxState state;
  cl::FxFrame out;
  Stage() {
    std::vector<uint8_t> bytes;
    std::string error;
    CHECK_MSG(br::write_bsp(br::sample_fixture(), br::Family::v29, &bytes, &error), error);
    map = cl::map_from_bytes(bytes, "halls", error);
    CHECK_MSG(map != nullptr, error);
    scene.map = map.get();
    state.on.trails = state.on.beams = true;
  }
};

}  // namespace

TEST(each_missile_leaves_its_own_strand_and_flies_as_its_own_ball) {
  cl::Missile rocket, grenade, nail, bolt, plasma, bfg;
  rocket.rocket = grenade.rocket = grenade.grenade = true;
  bolt.bolt = plasma.plasma = bfg.bfg = true;
  CHECK(cl::missile_strand(rocket)->id == "strand.rocket");
  CHECK(cl::missile_strand(grenade)->id == "strand.grenade");
  CHECK(cl::missile_strand(nail)->id == "strand.nail");
  CHECK(cl::missile_strand(bolt)->id == "strand.bolt");
  CHECK(cl::missile_strand(plasma)->id == "strand.plasma");
  CHECK(cl::missile_strand(bfg) == nullptr);
  grenade.fuse = true;  // our bomb
  CHECK(cl::missile_strand(grenade)->id == "strand.fuse");
  // The solid ones keep their models; the glowing ones are balls of light.
  for (const cl::Missile* m : {&rocket, &grenade, &nail})
    CHECK(cl::missile_orb(*m).look == nullptr);
  CHECK(cl::missile_orb(bolt).look->id == "orb.bolt");
  CHECK(cl::missile_orb(plasma).look->id == "orb.plasma");
  CHECK(cl::missile_orb(bfg).look->id == "orb.cannon");
}

TEST(a_bombs_fuse_burns_behind_it_whichever_way_its_models_tip) {
  const sh::Vec3f along = cl::fuse_end({10, 0, 0}, {0, 0, 0}, true);
  CHECK(along.x < 5 && std::abs(along.z) < 1e-3f);
  CHECK(cl::fuse_end({0, 0, 0}, {60, 0, 0}, true).z < -5);  // its nose up: the end hangs under it
  CHECK(cl::fuse_end({0, 0, 0}, {60, 0, 0}, false).z > 5);
}

TEST(a_ball_takes_the_place_of_its_model_and_grows_from_the_frame_it_was_first_seen) {
  Stage s;
  cl::Missile m;
  m.plasma = true;
  const cl::ShotOrb shot = cl::missile_orb(m);
  const double at[3] = {1, 2, 3}, way[3] = {0, 0, 1};
  cl::Placed model;
  model.entity = 9;
  s.out.models.push_back(model);
  cl::fly_orb(s.state, s.out, 9, shot, at, way, 5.0);  // its way not known yet: nothing drawn
  CHECK(s.out.models.empty() && s.out.orbs.empty());
  cl::fly_orb(s.state, s.out, 9, shot, at, way, 5.05);
  CHECK(s.out.orbs.size() == 1);
  if (!s.out.orbs.empty()) CHECK(std::abs(s.out.orbs[0].age_s - 0.05f) < 1e-6f);
}

TEST(a_bolt_is_not_drawn_before_its_way_is_known_nor_joined_to_the_last_one_of_its_number) {
  Stage s;
  const auto frame = [&](float x, double t) {
    cl::Missile m;
    m.bolt = true;
    m.entity = 9;
    m.origin = {x, 0, 40};
    s.out = {};
    std::vector<cl::Missile> missiles{m};
    cl::step_fx_flights(s.scene, s.state, t, 0.02, s.out, missiles);
    s.state.flights.swap(s.state.flights_next);
  };
  frame(0, 5.00);
  frame(0, 5.02);  // seen twice where it was thrown: nobody can say yet which way it flies
  CHECK(s.out.orbs.empty());
  frame(20, 5.04);
  CHECK(s.out.orbs.size() == 1 && s.out.trails.size() == 1);
  if (!s.out.orbs.empty()) CHECK(std::abs(s.out.orbs[0].way[0] - 1.0f) < 1e-5f);
  frame(-100, 5.06);  // the next shot, back at the gun
  CHECK(s.out.orbs.empty() && s.out.trails.empty());
  frame(-80, 5.08);
  CHECK(s.out.orbs.size() == 1 && s.out.trails.size() == 1);
}

TEST(a_line_through_the_waters_surface_is_cut_there) {
  Stage s;
  if (!s.map) return;
  const ge::render::StrandLook& look = *ge::render::strand_look("strand.pellet");
  cl::trail_line(s.scene, look, {100, 100, 60}, {400, 100, 60}, 1, s.out);
  CHECK(s.out.trail_lines.size() == 1 && !s.out.trail_lines[0].wet);
  // The room at its far end filled: every open leaf but the one the line starts in.
  br::Map& map = s.map->bsp.map;
  const float from[3] = {100, 100, 60};
  const uint32_t dry = br::leaf_at(map, from);
  int wet_leaves = 0;
  for (uint32_t i = 0; i < map.leaves.size(); ++i)
    if (i != dry && !map.leaves[i].solid) map.leaves[i].contents = -3, ++wet_leaves;
  // Straight up a wall of water: the first point of the hall in another leaf.
  sh::Vec3f to{};
  bool found = false;
  for (float x = 110; x < 500 && !found; x += 10)
    for (float y = 20; y < 380 && !found; y += 10) {
      const float p[3] = {x, y, 60};
      found = br::leaf_at(map, p) != dry && !map.leaves[br::leaf_at(map, p)].solid;
      to = {x, y, 60};
    }
  if (!found) return;  // one leaf fills the hall: nothing to cut at
  s.out.trail_lines.clear();
  cl::trail_line(s.scene, look, {100, 100, 60}, to, 1, s.out);
  CHECK(wet_leaves > 0 && s.out.trail_lines.size() == 2);
  if (s.out.trail_lines.size() != 2) return;
  CHECK(!s.out.trail_lines[0].wet && s.out.trail_lines[1].wet);
  CHECK(s.out.trail_lines[0].to[0] == s.out.trail_lines[1].from[0]);
  // A round fired the same way shows only what of it runs in the water.
  s.out.trail_lines.clear();
  cl::round_line(s.scene, s.state, {100, 100, 60}, to, s.out);
  CHECK(s.out.trail_lines.size() == 1 && s.out.trail_lines[0].wet);
}

TEST(a_round_leaves_no_line_in_the_air) {
  Stage s;
  for (int i = 0; i < 9; ++i)
    cl::round_line(s.scene, s.state, {100, 100, 60}, {400, 100, 60}, s.out);
  CHECK(s.out.trail_lines.empty());
}

TEST(a_barrel_smokes_for_a_moment_once_its_gun_stops) {
  Stage s;
  const double muzzle[3] = {0, 1, 0};
  cl::barrel_wisp(s.state, true, true, muzzle, 1.0, s.out);  // firing: only the flash
  CHECK(s.out.trails.empty());
  cl::barrel_wisp(s.state, true, false, muzzle, 1.3, s.out);
  CHECK(s.out.trails.size() == 1 && s.out.trails[0].look->id == "strand.wisp");
  cl::barrel_wisp(s.state, true, false, muzzle, 5.0, s.out);  // long cold
  CHECK(s.out.trails.size() == 1);
}

TEST(a_bolt_lands_on_a_wall_or_ends_in_the_air) {
  Stage s;
  if (!s.map) return;
  cl::HeldBeam b;
  b.map_from = {300, 200, 60};
  b.map_to = {300, 383, 60};  // the hall's north wall is y 384
  cl::land_bolt(s.scene, s.state, b, 1.0, s.out);
  CHECK(b.shot.lands && !b.wet);
  b.map_to = {300, 388, 60};  // told a little past it
  cl::land_bolt(s.scene, s.state, b, 1.0, s.out);
  CHECK(b.shot.lands);
  b.map_to = {300, 300, 60};
  cl::land_bolt(s.scene, s.state, b, 1.0, s.out);
  CHECK(!b.shot.lands && s.out.trail_lines.empty());
}

// A rocket in slow motion, its place rounded as a recording's is: its flame points straight back
// along its way in every picture, and stays while the world stands still.
TEST(a_rockets_flame_points_along_its_way_however_slowly_it_flies) {
  Stage s;
  cl::Missile m;
  m.rocket = true;
  m.entity = 40;
  double worst = 1;
  int seen = 0, pictures = 0;
  for (int i = 0; i < 90; i++) {
    const float x =
        -60.0f + static_cast<float>(std::min(i, 70)) * 0.9f;  // the last 20 pictures: stopped
    m.origin = {std::round(x * 8) / 8, std::round(x * 0.5f * 8) / 8, 100};
    std::vector<cl::Missile> flying{m};
    s.scene.missiles = flying;
    cl::step_fx(s.scene, s.state, 1 + i / 60.0, 1 / 60.0, s.out);
    if (i < 20) continue;  // out of the tube, its motor lit
    pictures++;
    for (const ge::render::MuzzleFire& f : s.out.flames) {
      seen++;
      const double along = -(f.pose.dir[0] + f.pose.dir[2] * 0.5) / std::sqrt(1.25);
      worst = std::min(worst, along);
    }
  }
  CHECK_MSG(seen == pictures, std::to_string(seen) + " of " + std::to_string(pictures));
  CHECK_MSG(worst > 0.99, std::to_string(worst));
}

// A picture between two frames of a recording: the trail starts where the rocket is drawn.
TEST(a_recordings_missile_lays_its_trail_where_its_model_is_drawn) {
  cl::DemoState read, drawn;
  read.entities.resize(50);
  read.entities[40].present = true;
  read.entities[40].origin = {100, 0, 0};
  drawn.entities = read.entities;
  drawn.entities[40].origin = {80, 0, 0};
  drawn.entities[40].angles = {0, 90, 0};
  cl::DemoFx fx;
  cl::Missile m;
  m.entity = 40;
  m.origin = read.entities[40].origin;
  fx.missiles.push_back(m);
  cl::demo_missiles_at(drawn, fx);
  CHECK(fx.missiles[0].origin.x == 80 && fx.missiles[0].yaw == 90);
  drawn.entities[40].present = false;  // gone from the picture: left where it was read
  drawn.entities[40].origin = {0, 0, 0};
  cl::demo_missiles_at(drawn, fx);
  CHECK(fx.missiles[0].origin.x == 80);
}
