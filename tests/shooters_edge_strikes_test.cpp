// A ROUND'S HIT ON THE MAP AS A STRIKE (client/effects/world_fx_strikes.cpp): the round each
// message says, the way it came (its own line, the missile that flew there), the face and stuff it
// broke, a shot's pellets each on the wall it reaches, a moving door's hit with no hole left in the
// air, what r_hits and r_decals each take away, the crater a blast breaks out of a wall, and the
// globe of gas one is under water.
//
// ge:summary Tests: a round's hit as an engine strike: its round, its way, its wall, its pellets
// ge:keywords test strike strike_map strike_effect struck_round nail pellet hole r_hits r_decals
// ge:keywords strike_blast_mark crater blast_under_water globe
// ge:keywords surface_near drawn_lights curved-wall
// ge:skill render shooter testing
#include <cmath>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/write.hpp"
#include "check.hpp"
#include "shooters_edge/app/weapon_fx.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/effects/world_fx_internal.hpp"
#include "shooters_edge/client/listen/listen.hpp"

namespace cl = shooters_edge::client;
namespace br = ge::bsp;
namespace sh = ge::shooter;
namespace in = shooters_edge::client::detail::world_fx;

namespace {

// The fixture halls: a brick hall 512 by 384 units, 256 high, a metal doorway in its east wall; in
// the 46 family a curved vault hangs in another room.
std::unique_ptr<cl::LoadedMap> halls(br::Family family = br::Family::v29) {
  std::vector<uint8_t> bytes;
  std::string error;
  CHECK_MSG(br::write_bsp(br::sample_fixture(), family, &bytes, &error), error);
  std::unique_ptr<cl::LoadedMap> map = cl::map_from_bytes(bytes, "halls", error);
  CHECK_MSG(map != nullptr, error);
  return map;
}

struct Stage {
  std::unique_ptr<cl::LoadedMap> map = halls();
  cl::FxScene scene;
  cl::FxState state;
  cl::FxFrame out;
  Stage() {
    scene.map = map.get();
    state.on.hits = state.on.decals = true;
  }
};

constexpr sh::Vec3f kEye = {128, 192, 46};

cl::Effect hit_at(cl::EffectKind kind, sh::Vec3f at, int count = 1) {
  cl::Effect e;
  e.kind = kind;
  e.at = at;
  e.count = count;
  return e;
}

}  // namespace

TEST(each_message_names_the_round_it_stands_for) {
  using K = cl::EffectKind;
  CHECK(cl::struck_round(hit_at(K::impact, {})).id == "round.pellet");
  CHECK(cl::struck_round(hit_at(K::spike, {})).id == "round.nail");
  CHECK(cl::struck_round(hit_at(K::spike, {}, 2)).id == "round.spike");
  cl::Effect big = hit_at(K::spike, {});
  big.code = 1;
  CHECK(cl::struck_round(big).id == "round.spike");
  cl::Effect q2 = hit_at(K::impact, {});
  q2.q2_specks = 40;
  CHECK(cl::struck_round(q2).id == "round.bullet");
  q2.code = 4;  // its shotgun's
  CHECK(cl::struck_round(q2).id == "round.pellet");
  q2.round = "round.slug";  // what the game said goes first
  CHECK(cl::struck_round(q2).id == "round.slug");
}

TEST(a_round_breaks_the_face_its_line_meets) {
  Stage s;
  if (!s.map) return;
  // Along a slant into the hall's north wall (y 384), told a little short of it as a server does.
  cl::Effect e = hit_at(cl::EffectKind::spike, {300, 381, 60});
  e.end = {200, 192, 60};
  cl::strike_effect(s.scene, s.state, e, kEye, 2.0, s.out);
  CHECK(s.out.strikes.size() == 1);
  if (s.out.strikes.size() != 1) return;
  const cl::RoundHit& h = s.out.strikes[0];
  CHECK(h.round.id == "round.nail" && h.round.crater_m > 0 && h.round.nail_m > 0);
  CHECK(std::abs(h.strike.at[2] - 384 * br::kUnitM) < 1e-4);  // on the wall itself
  CHECK(h.strike.normal[2] < -0.99);                          // facing back into the hall
  CHECK(h.strike.dir[0] > 0.3 && h.strike.dir[2] > 0.8);
  CHECK(h.strike.surface != nullptr && h.strike.born_s == 2.0 && !h.strike.wet);
  CHECK(std::abs(h.strike.floor_y) < 0.1);  // the hall's floor under it
}

TEST(hot_hits_light_the_room_and_near_ones_share_a_light) {
  Stage s;
  if (!s.map) return;
  const auto hit = [&](const char* round, float x, double t) {
    const ge::render::StrikeRound* r = ge::render::strike_round(round);
    CHECK(r != nullptr);
    if (r != nullptr) cl::strike_map(s.scene, s.state, {x, 200, 60}, {x, 383, 60}, *r, t, s.out);
  };
  hit("round.nail", 300, 1);  // hot, not white-hot: no light of its own
  CHECK(s.state.glows.empty());
  hit("round.plasma", 300, 1);
  CHECK(s.state.glows.size() == 2);  // the flash in its colour, and its hole's orange
  if (s.state.glows.size() != 2) return;
  CHECK(s.state.glows[0].glow.rgb[2] > s.state.glows[0].glow.rgb[0]);
  CHECK(s.state.glows[1].glow.rgb[0] > s.state.glows[1].glow.rgb[2]);
  hit("round.plasma", 304, 1.05);  // beside it: lit anew, not once more
  CHECK(s.state.glows.size() == 2 && s.state.glows[0].born == 1.05);
  hit("round.plasma", 150, 1.05);
  CHECK(s.state.glows.size() == 4);
  s.out.lights.clear();
  cl::scripted_lights(s.state, 1.5, s.out);  // the flashes over, the holes cooling
  CHECK(s.out.lights.size() == 2);
}

TEST(a_saw_cuts_the_way_its_teeth_travel_and_lights_the_room_off_metal) {
  Stage s;
  if (!s.map) return;
  s.state.on.trails = true;
  const auto saw = [&](sh::Vec3f from, sh::Vec3f at) {
    cl::Effect e = hit_at(cl::EffectKind::impact, at);
    e.round = "round.saw";
    e.end = from;
    s.out.strikes.clear();
    cl::strike_effect(s.scene, s.state, e, kEye, 1.0, s.out);
    CHECK(s.out.strikes.size() == 1);
    return s.out.strikes.empty() ? cl::RoundHit{} : s.out.strikes[0];
  };
  const cl::RoundHit wall = saw({300, 340, 60}, {300, 383, 60});
  CHECK(wall.round.cut_m > 0 && wall.strike.dir[1] < -0.999);  // down the wall
  CHECK(s.out.trail_lines.empty());                            // no round flew
  CHECK(s.state.glows.empty());                                // brick sparks little
  const cl::RoundHit floor = saw({300, 200, 40}, {330, 200, 1});
  CHECK(floor.strike.dir[0] < -0.999);                            // toward whoever holds it
  const cl::RoundHit door = saw({300, 200, 60}, {300, 260, 60});  // what moves: metal
  CHECK(door.round.cut_m == 0 && s.state.glows.size() == 1);
}

TEST(a_nail_came_the_way_its_missile_flew_not_from_the_eye) {
  Stage s;
  if (!s.map) return;
  cl::FxState::Flight f;
  f.at = {300, 300, 60};
  f.dir = {0, 1, 0};
  f.nail = true;
  s.state.flights_was[7] = f;
  cl::strike_effect(s.scene, s.state, hit_at(cl::EffectKind::spike, {300, 382, 60}), kEye, 1.0,
                    s.out);
  CHECK(s.out.strikes.size() == 1);
  if (s.out.strikes.size() == 1) CHECK(s.out.strikes[0].strike.dir[2] > 0.999);
}

TEST(a_hit_told_as_a_point_twice_came_from_who_aimed_at_it) {
  Stage s;
  if (!s.map) return;
  cl::Effect e = hit_at(cl::EffectKind::impact, {300, 382, 30});
  e.end = e.at;  // Quake II's messages of a hit: no line of their own
  cl::strike_effect(s.scene, s.state, e, kEye, 1.0, s.out);
  CHECK(s.out.strikes.size() == 1);
  if (s.out.strikes.size() != 1) return;
  const auto& dir = s.out.strikes[0].strike.dir;
  CHECK(dir[0] > 0.5 && dir[1] < 0 && dir[2] > 0.5);  // out of the eye and down, never straight up
}

TEST(a_shots_pellets_each_strike_the_wall_they_reach) {
  Stage s;
  if (!s.map) return;
  cl::Effect e = hit_at(cl::EffectKind::impact, {500, 381, 60}, 14);
  e.end = {380, 192, 60};
  cl::strike_effect(s.scene, s.state, e, kEye, 1.0, s.out);
  CHECK_MSG(s.out.strikes.size() == 14, std::to_string(s.out.strikes.size()));
  int north = 0, east = 0;
  for (const cl::RoundHit& h : s.out.strikes) {
    const bool on_north = std::abs(h.strike.at[2] - 384 * br::kUnitM) < 1e-3;
    const bool on_east = std::abs(h.strike.at[0] - 512 * br::kUnitM) < 1e-3;
    CHECK(on_north || on_east);
    north += on_north, east += on_east;
  }
  CHECK(north > 0 && east > 0);  // across the corner: both walls
}

TEST(a_hit_on_what_moves_leaves_no_hole_in_the_air) {
  Stage s;
  if (!s.map) return;
  cl::Effect e = hit_at(cl::EffectKind::spike, {256, 192, 100});  // a lift in the open hall
  e.end = {200, 192, 100};
  cl::strike_effect(s.scene, s.state, e, kEye, 1.0, s.out);
  CHECK(s.out.strikes.size() == 1);
  if (s.out.strikes.size() != 1) return;
  const cl::RoundHit& h = s.out.strikes[0];
  CHECK(h.round.crater_m == 0 && h.round.nail_m == 0 && h.round.throws > 0);
  CHECK(h.strike.normal[0] < -0.99);  // thrown back the way it came
}

TEST(r_hits_takes_what_flies_and_r_decals_the_hole) {
  Stage s;
  if (!s.map) return;
  cl::Effect e = hit_at(cl::EffectKind::impact, {300, 381, 60});
  e.end = {300, 192, 60};
  s.state.on.hits = false;
  cl::strike_effect(s.scene, s.state, e, kEye, 1.0, s.out);
  s.state.on.hits = true, s.state.on.decals = false;
  cl::strike_effect(s.scene, s.state, e, kEye, 1.0, s.out);
  s.state.on.hits = false;
  cl::strike_effect(s.scene, s.state, e, kEye, 1.0, s.out);  // neither: nothing
  CHECK(s.out.strikes.size() == 2);
  if (s.out.strikes.size() != 2) return;
  CHECK(s.out.strikes[0].round.throws == 0 && s.out.strikes[0].round.crater_m > 0);
  CHECK(s.out.strikes[1].round.throws > 0 && s.out.strikes[1].round.crater_m == 0);
}

TEST(a_blast_against_a_wall_breaks_a_crater_out_of_it) {
  Stage s;
  if (!s.map) return;
  std::vector<ge::render::Blast> blasts;
  shooters_edge::effects::Particles births;
  const double at[3] = {300 * br::kUnitM, 60 * br::kUnitM, 380 * br::kUnitM},
               out_of[3] = {0, 0, -1};
  shooters_edge::effects::blast(at, out_of, 7, 1.0, &blasts, &births);
  cl::strike_blast_mark(s.scene, s.state, blasts[0], {300, 370, 60}, {300, 384, 60}, s.out);
  CHECK(s.out.strikes.size() == 1);
  if (s.out.strikes.size() != 1) return;
  CHECK(s.out.strikes[0].round.id == "round.blast" && s.out.strikes[0].strike.normal[2] < -0.99);
  s.state.on.decals = false;  // r_decals off: no crater
  cl::strike_blast_mark(s.scene, s.state, blasts[0], {300, 370, 60}, {300, 384, 60}, s.out);
  CHECK(s.out.strikes.size() == 1);
}

// A curved wall has no solid at its back, so a line that comes out of it meets it as well. A blast
// close under a vault is thrown down off it, into the room, not up into the vault where neither its
// fire nor its light would be seen.
TEST(a_blast_by_a_curved_wall_is_thrown_into_the_room) {
  const std::unique_ptr<cl::LoadedMap> map = halls(br::Family::v46);
  if (!map) return;
  // The vault's crown: 240 units up at x 448.
  // The fixture marks its patch in no leaf: marked in the vault's own, as a compiler does.
  br::Map& m = map->bsp.map;
  const float under[3] = {448, 672, 234};
  br::Leaf& leaf = m.leaves[br::leaf_at(m, under)];
  const std::vector<uint32_t> had(m.marks.begin() + leaf.first_mark,
                                  m.marks.begin() + leaf.first_mark + leaf.marks);
  leaf.first_mark = uint32_t(m.marks.size());
  m.marks.insert(m.marks.end(), had.begin(), had.end());
  m.marks.push_back(m.patch_grids.at(0).surface);
  leaf.marks = uint32_t(had.size()) + 1;
  // Its front is its upper side: turned to face the room under it.
  const br::Surface& vault = m.surfaces[m.patch_grids[0].surface];
  for (uint32_t t = 0; t < vault.count; t += 3)
    std::swap(m.indices[vault.first + t + 1], m.indices[vault.first + t + 2]);
  double n[3], off = 0;
  CHECK(in::surface_near(*map, {448, 672, 236}, n, &off));
  CHECK(n[1] < -0.9);
  CHECK(off > 0 && off < 8 * br::kUnitM);
}

// The modern look turns the moment's lights down; a gun's flash, an explosion and
// what flies from a gun get theirs back, a bolt's light reaching further.
// The classic look's are the game's own.
TEST(what_a_shot_lights_is_boosted_in_the_modern_look_alone) {
  namespace fx = shooters_edge::effects;
  fx::Light blast, gun, rocket, bolt, lamp;
  blast.group = fx::kLightExplosion, gun.group = fx::kLightMuzzle, rocket.group = fx::kLightRocket;
  bolt.group = fx::kLightShot;
  const std::vector<fx::Light> lights = {blast, gun, rocket, bolt, lamp};
  std::vector<fx::Light> keep;
  const auto modern = cl::drawn_lights(lights, true, true, keep);
  CHECK(modern[0].boost == blast.boost * fx::kExplosionBoost);
  CHECK(modern[1].boost == gun.boost * fx::kMuzzleBoost);
  CHECK(modern[2].boost == rocket.boost * fx::kFlightBoost);
  CHECK(modern[3].boost == bolt.boost * fx::kFlightBoost);
  CHECK(modern[3].radius == bolt.radius * fx::kShotReach);
  CHECK(modern[4].boost == lamp.boost && modern[4].radius == lamp.radius);
  // r_fx_lights_reach 0: as bright, but no further than the games' own.
  std::vector<fx::Light> far = lights;
  for (fx::Light& l : far) l.radius = 50;
  const auto held = cl::drawn_lights(far, true, true, keep, false);
  CHECK(held[0].radius == fx::kGameBlastReachM && held[2].radius == fx::kGameShotReachM);
  CHECK(held[3].radius == fx::kGameShotReachM && held[4].radius == 50);
  CHECK(held[2].boost == rocket.boost * fx::kFlightBoost);
  const auto classic = cl::drawn_lights(lights, false, true, keep);
  CHECK(classic.data() == lights.data());
}

// A rocket goes off 8 units back along its path: a shallow one is a hand over the floor and a long
// way short of where it touched. Its crater is in the floor under it all the same.
TEST(a_shallow_rocket_still_tears_its_crater) {
  Stage s;
  if (!s.map) return;
  const auto crater = [&](const sh::Vec3f& dir, const sh::Vec3f& hit, const double want[3]) {
    const sh::Vec3f boom = sh::mad(hit, -8, dir);
    s.state.flights.clear();
    s.state.flights[7] = {sh::mad(hit, -20, dir), dir};
    s.out = {};
    double n[3], off = 0;
    CHECK(in::struck_along(*s.map, s.state.flights, boom, n, &off));
    const double p[3] = {boom.x * br::kUnitM, boom.z * br::kUnitM, boom.y * br::kUnitM};
    std::vector<ge::render::Blast> blasts;
    shooters_edge::effects::Particles births;
    shooters_edge::effects::blast(p, n, 7, 1.0, &blasts, &births);
    const ge::camera::Vec3 on = {p[0] - n[0] * off, p[1] - n[1] * off, p[2] - n[2] * off};
    cl::strike_blast_mark(s.scene, s.state, blasts[0], boom, in::map_point(on), s.out);
    CHECK(s.out.strikes.size() == 1);
    if (s.out.strikes.size() != 1) return;
    const auto& k = s.out.strikes[0].strike;
    for (int c = 0; c < 3; ++c) CHECK(std::abs(k.normal[c] - want[c]) < 0.01);
    CHECK(std::abs((k.at[0] - on.x) * n[0] + (k.at[1] - on.y) * n[1] + (k.at[2] - on.z) * n[2]) <
          0.01);
  };
  const double up[3] = {0, 1, 0}, south[3] = {0, 0, -1};
  for (const double deg : {10.0, 20.0, 45.0, 80.0}) {
    const float c = float(std::cos(deg * 0.017453292519943295)),
                z = float(std::sin(deg * 0.017453292519943295));
    crater({0, c, -z}, {300, 200, 0.1f}, up);                    // into the floor
    crater({0, c, -z}, {300, 383.9f, 60}, south);                // and into a wall from above
    crater({c * 0.6f, c * 0.8f, -z}, {500, 383.9f, 20}, south);  // near a corner of it
  }
}

TEST(a_blast_under_water_is_a_globe_of_gas_with_the_surface_over_it) {
  Stage s;
  if (!s.map) return;
  std::vector<ge::render::Blast> blasts;
  shooters_edge::effects::Particles births;
  const double at[3] = {256 * br::kUnitM, 60 * br::kUnitM, 192 * br::kUnitM};
  shooters_edge::effects::blast(at, nullptr, 7, 1.0, &blasts, &births);
  CHECK(!cl::blast_under_water(s.scene, s.state, blasts[0], nullptr, 1.0, s.out));  // in air
  CHECK(s.out.globes.empty() && s.state.wet_flashes.empty());
  for (br::Leaf& leaf : s.map->bsp.map.leaves)  // the whole hall filled, to its ceiling
    if (!leaf.solid) leaf.contents = -3;
  CHECK(cl::blast_under_water(s.scene, s.state, blasts[0], nullptr, 1.0, s.out));
  CHECK(s.out.globes.size() == 1 && s.state.wet_flashes.size() == 1);
  if (s.out.globes.size() != 1) return;
  const ge::render::GasGlobe& g = s.out.globes[0];
  CHECK(g.born_s == 1.0 && g.radius_m > 0.3);
  CHECK(std::abs(g.surface_y - 256 * br::kUnitM) < 1 * br::kUnitM);
}
