// kits/bsp/app/bsp_flames.hpp: a wall torch's and a large flame's light entities become
// flames over their origins, a plain lamp none, and each fire's level and light follow its puffs;
// as bonfires a large flame burns twice as tall in five tongues and throws sparks up its wind, and
// a large one in a lantern's cage burns bigger with no sparks, and a wall torch and a small flame
// stay as they were.
//
// ge:summary Tests for the map's fires: which lights burn, where, and their level
// ge:keywords test brush bsp torch flame fire bsp_fires flicker-sync bonfire bonfire_sparks
// ge:keywords fire_flicker fire-pace kfirepace puff_hz flame-puffs
// ge:skill bsp testing
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "bsp/app/bsp_flames.hpp"
#include "check.hpp"

namespace {

namespace ba = ge::bsp::app;

ba::Scene three_lights() {
  ba::Scene s;
  ba::PointLight torch, large, lamp;
  torch.pos[0] = 1;
  torch.flame = true;
  torch.fire = ba::Fire::wall_torch;
  torch.flicker = ba::Flicker::candle;
  torch.seed = 7;
  large.pos[0] = 4;
  large.flame = true;
  large.fire = ba::Fire::large;
  large.flicker = ba::Flicker::candle;
  large.seed = 9;
  s.lights = {torch, lamp, large};
  return s;
}

}  // namespace

TEST(the_fires_burn_where_their_lights_are) {
  const ba::Scene s = three_lights();
  std::vector<ge::render::Flame> fires;
  ba::bsp_fires(s, 1.0, 2.0, fires);
  CHECK(fires.size() == 2);
  // The torch's flame roots in its pitch head, below the light's origin, so its gas wraps the head.
  CHECK(fires[0].base[0] == 1 && fires[0].base[1] < 0 && fires[0].seed == 7);
  CHECK(fires[1].base[0] == 4 && fires[1].height_m > fires[0].height_m);
}

TEST(a_fire_burns_as_its_light_flickers) {
  const ba::Scene s = three_lights();
  std::vector<ge::render::Flame> fires;
  for (int i = 0; i < 20; ++i) {
    const double t = i * 0.07;
    ba::bsp_fires(s, t, 2.0, fires);
    // The gas's level and the wall's light are one: the flame's puffs.
    const double want = ba::fire_flicker(s.lights[0], t, {}) / ba::kFireFlickerMean;
    CHECK(std::abs(fires[0].level - want) < 1e-5);
    CHECK(fires[0].level > 0.85f && fires[0].level < 1.15f);
    CHECK(std::abs(fires[0].level - ge::render::flame_puff_level(fires[0], t)) < 1e-6f);
  }
  // A light that is no fire keeps its own flicker.
  CHECK(ba::fire_flicker(s.lights[1], 2.0, {}) == ba::flicker_at(s.lights[1], 2.0));
}

TEST(a_fire_puffs_at_a_real_flames_rate_for_its_width) {
  const ba::Scene s = three_lights();
  std::vector<ge::render::Flame> fires;
  ba::FireLook look;
  look.bonfires = true;
  ba::bsp_fires(s, 1.0, 2.0, fires, look);
  // A wall torch puffs three or four times a second, a bonfire's body once or twice.
  CHECK(fires[0].puff_hz > 2.5f && fires[0].puff_hz < 4.5f);
  CHECK(fires[1].puff_hz > 1.0f && fires[1].puff_hz < 2.0f);
}

TEST(the_fires_pace_slows_the_puffs_and_the_light_and_keeps_the_lean) {
  const ba::Scene s = three_lights();
  std::vector<ge::render::Flame> as_made, slow;
  ba::FireLook made;
  made.pace = 1;
  made.bonfires = true;
  made.air[0] = 2;
  ba::FireLook paced = made;
  paced.pace = 0.4;
  ba::bsp_fires(s, 3.0, 2.0, as_made, made);
  ba::bsp_fires(s, 3.0, 2.0, slow, paced);
  CHECK(as_made.size() == slow.size());
  for (size_t i = 0; i < slow.size(); ++i) {
    CHECK(std::abs(slow[i].puff_hz - 0.4f * as_made[i].puff_hz) < 1e-5f);
    if (i == 0) continue;  // the torch stands in no wind
    // The air past a bonfire slowed as much as its rise: the tip leans as far downwind.
    CHECK(std::abs(slow[i].wind[0] / slow[i].rise_mps - as_made[i].wind[0] / as_made[i].rise_mps) <
          1e-5f);
  }
  // The light keeps step: the paced fire at 3 s is the one as made at 1.2 s.
  ba::bsp_fires(s, 1.2, 2.0, as_made, made);
  CHECK(std::abs(slow[0].level - as_made[0].level) < 1e-5f);
}

TEST(a_large_flame_burns_as_a_bonfire_and_a_wall_torch_stays_a_torch) {
  const ba::Scene s = three_lights();
  std::vector<ge::render::Flame> plain, bon;
  ba::bsp_fires(s, 1.0, 2.0, plain);
  ba::FireLook look;
  look.bonfires = true;
  ba::bsp_fires(s, 1.0, 2.0, bon, look);
  CHECK(bon.size() == 6);  // the torch, then the bonfire's body and its four tongues
  CHECK(bon[0].height_m == plain[0].height_m && bon[0].radius_m == plain[0].radius_m);
  CHECK(bon[1].height_m > 1.9f * plain[1].height_m && bon[1].radius_m > 2 * plain[1].radius_m);
  for (int k = 2; k < 6; ++k) {
    CHECK(bon[k].height_m < bon[1].height_m);
    CHECK(std::abs(std::hypot(bon[k].base[0] - 4, bon[k].base[2]) - ba::kBonfireBed) < 1e-9);
  }
  // Its light shines from higher up and softer.
  CHECK(ba::fire_light_lift(s.lights[2], true) > ba::fire_light_lift(s.lights[2]));
  CHECK(ba::fire_light_size(s.lights[2], true) > ba::fire_light_size(s.lights[2]));
  CHECK(ba::fire_light_lift(s.lights[0], true) == ba::fire_light_lift(s.lights[0]));
}

TEST(a_bonfire_throws_sparks_that_go_with_the_wind_where_the_sky_is_open) {
  ba::Scene s = three_lights();
  ba::FireLook look;
  std::vector<ge::render::Particle> none;
  ba::bonfire_sparks(s, 0, 4, look, none);
  CHECK(none.empty());  // no bonfires, no sparks
  look.bonfires = true;
  look.draught = 0;
  look.air[0] = 6;
  std::vector<ge::render::Particle> in, out;
  ba::bonfire_sparks(s, 0, 4, look, in);  // under a roof: the wind does not reach it
  s.lights[2].sky = 1;
  ba::bonfire_sparks(s, 0, 4, look, out);  // under the open sky
  CHECK(in.size() == out.size() && static_cast<double>(in.size()) > 3 * ba::kBonfireSparks);
  double rise = 0, drift_in = 0, drift_out = 0;
  for (size_t i = 0; i < in.size(); ++i) {
    CHECK(std::abs(in[i].p[0] - 4) < 3 && in[i].kelvin > 0);  // over the bonfire, not the torch
    rise += in[i].p[1] - s.lights[2].pos[1];
    drift_in += in[i].p[0] - 4;
    drift_out += out[i].p[0] - 4;
  }
  const double n = static_cast<double>(in.size());
  CHECK(rise / n > 0.5);
  CHECK(std::abs(drift_in / n) < 0.2 && drift_out / n > 1);
}

TEST(a_large_flame_in_a_lanterns_cage_burns_bigger_but_no_bonfire) {
  // A map with no tree (a synthetic scene) places nothing: every large flame keeps its room.
  ba::Scene s = three_lights();
  ba::place_fires(s);
  CHECK(s.lights[2].fire == ba::Fire::large && s.lights[2].sky == 0);
  std::vector<ge::render::Flame> plain, lit;
  s.lights[2].fire = ba::Fire::lantern;
  ba::bsp_fires(s, 1.0, 2.0, plain);
  ba::FireLook look;
  look.bonfires = true;
  ba::bsp_fires(s, 1.0, 2.0, lit, look);
  // One flame, taller and wider than the pack's large flame and smaller than a bonfire.
  CHECK(plain.size() == 2 && lit.size() == 2);
  CHECK(lit[1].height_m > 1.3f * plain[1].height_m && lit[1].height_m < 1.6f);
  CHECK(lit[1].radius_m > 1.4f * plain[1].radius_m);
  CHECK(ba::fire_light_gain(s.lights[2], true) > 1 &&
        ba::fire_light_gain(s.lights[2], true) < ba::kBonfireLight);
  std::vector<ge::render::Particle> sparks;
  ba::bonfire_sparks(s, 0, 2, look, sparks);
  CHECK(sparks.empty());
  // A small flame is drawn as a large one's either way, its light where it was.
  s.lights[2].fire = ba::Fire::flame;
  ba::bsp_fires(s, 1.0, 2.0, lit, look);
  CHECK(lit[1].height_m == plain[1].height_m);
  CHECK(ba::fire_light_lift(s.lights[2], true) == ba::fire_light_lift(s.lights[2]));
}

TEST(a_fires_flame_wanders_a_few_centimetres_and_a_lamp_of_glass_stands_still) {
  const ba::Scene s = three_lights();
  const ba::FireLook look;
  float off[3], again[3], far = 0, before[3];
  ba::fire_sway(s.lights[0], 0, look, before);
  for (int i = 1; i <= 600; ++i) {
    ba::fire_sway(s.lights[0], i / 60.0, look, off);
    for (int k = 0; k < 3; ++k) {
      far = std::max(far, std::abs(off[k]));
      CHECK(std::abs(off[k] - before[k]) < 0.015f);  // no jump from one frame to the next
      before[k] = off[k];
    }
  }
  CHECK(far > 0.03f && far < 0.09f);
  // The same moment, the same place: a demo watched twice throws the same shadows.
  ba::fire_sway(s.lights[0], 3.5, look, off);
  ba::fire_sway(s.lights[0], 3.5, look, again);
  for (int k = 0; k < 3; ++k) CHECK(off[k] == again[k]);
  ba::fire_sway(s.lights[1], 3.5, look, off);
  CHECK(off[0] == 0 && off[1] == 0 && off[2] == 0);
}

TEST(a_fires_shadows_are_thrown_from_the_middle_of_its_gas) {
  const ba::Scene s = three_lights();
  // The lamp at the torch's head: straight up from it, into the flame and not over its tip.
  float up[3];
  ba::fire_stand(s.lights[0], s.lights[0].pos, false, up);
  const double height = ba::fire_height(s.lights[0]) * ge::bsp::kUnitM;
  CHECK(up[1] > 0.05f && up[1] < height);
  // A lamp a step out from the flame, as maps have them: the same place.
  const double out[3] = {s.lights[0].pos[0] + 0.3, s.lights[0].pos[1], s.lights[0].pos[2]};
  float off[3];
  ba::fire_stand(s.lights[0], out, false, off);
  CHECK(std::abs(off[0] + 0.3f - up[0]) < 1e-5f && std::abs(off[1] - up[1]) < 1e-5f);
  // One too far from it to be its own stands where the map has it, and so does a lamp of glass.
  const double far[3] = {out[0] + ba::kFireStandM + 0.5, out[1], out[2]};
  ba::fire_stand(s.lights[0], far, false, off);
  CHECK(off[0] == 0 && off[1] == 0 && off[2] == 0);
  ba::fire_stand(s.lights[1], s.lights[1].pos, false, off);
  CHECK(off[0] == 0 && off[1] == 0 && off[2] == 0);
}

TEST(a_lamp_burns_in_the_fire_it_stands_at) {
  using Kind = ge::bake::LightKind;
  struct Case {
    double x, y;
    Kind kind;
    int32_t fire;  // which of the scene's lights burns there, -1 for none
  };
  const Case cases[] = {
      {1.2, 0, Kind::point, 0},  // at the torch
      {0, 0, Kind::point, -1},   // the plain lamp, a metre from the torch
      {4, 0.4, Kind::point, 2},  // in the large flame's gas
      {1.2, 0, Kind::sun, -1},   // the sun stands nowhere
  };
  const ba::Scene s = three_lights();
  for (const Case& c : cases) {
    ge::bake::Light lamp;
    lamp.kind = c.kind;
    lamp.pos[0] = c.x;
    lamp.pos[1] = c.y;
    const std::vector<int32_t> found = ba::lamp_fires({&lamp, 1}, s.lights);
    CHECK(found == std::vector<int32_t>{c.fire});
  }
}
