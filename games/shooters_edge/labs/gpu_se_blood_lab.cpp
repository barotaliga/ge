// LAB `se-blood`: THE BLOOD A FIGHT LEAVES, OVER TIME. On a real map (`--game=<install>`, the
// folder holding the game's packs; `--classic=q1|q2`, `--map`) a player stands a step off a wall
// and is hit again and again for `--fight` seconds, a pellet's blood a hit as a match sends it
// (Effect blood, its count of pellets), seen from a camera off to the side of the line of fire;
// the window draws it (client/world/world_draw.hpp, the modern look, r_blood on): the spray, the
// spatter on the wall behind him, the drips running down it, the pool gathering on the floor
// under him and mirroring the room while it is wet, and all of it darkening as it dries.
// The blow is `--weapon`'s (pellet, nail or axe), struck from a shooter in front of him: the wounds
// on his skin, entry and (a nail's) exit, soak his clothes and run down them, drops falling from
// them; at `--walk` s he walks off out of the pool, leaving bloody prints a stride apart.
// Pictures at `--moments` (s from the first hit), from the side, from close over the pool and
// from in front of him (his wounds); `--time=N` prices each moment's frame on the GPU (N frames
// timed from the side and over the pool: the span and each pass), the same scene every run.
// The spot is found by the map's own spawns (`--spot` picks another of them), so no coordinates
// are needed; PRIVATE pictures only (the game's own maps and models). `--at=button` puts the pool
// before one of the map's wall buttons instead, seen from one place looking level at the button
// and tilted down at the floor (the button off the picture): whether the wet pool still mirrors
// what the screen no longer holds (r_reflections_probe, render/room_probe.hpp).
//
// `--burst=S` bursts him into pieces at S s, flung away from a blast on the shooter's side: the
// blood a burst body throws (r_blood_gibs, client/effects/world_fx_blood.cpp) on the wall, the
// ceiling and the floor round him.
//
// `--corpse=1` kills him at the start: he falls dead (v_ragdoll) and every hit after is a shot into
// a dead body, which bursts once the shots have done a body's worth of damage (v_ragdoll,
// client/effects/world_fx_corpses.cpp: its own pieces, flying by the blow that burst it);
// `--blast=S` sets a rocket off on the floor before him at S s instead of the shots.
//
// Without `--game` (the smoke run) it is the CPU half alone: every blood kind of engine/detail's
// decals, its colour, opacity, gloss and spread at ages through its life (deterministic).
//
// ge:summary Lab: a fight's blood on a real map over time: spatter, drips, pools, drying
// ge:keywords lab se-blood blood pool drip dry darken reflection r_blood r_blood_time
// ge:keywords r_blood_reflect blood-pool blood-drip time-lapse wound exit-wound boot-print
// ge:keywords blood-on-body by-weapon blood-cost decal-cost gpu-span
// ge:keywords r_reflections_probe room-probe button-reflection reflection-off-screen
// ge:keywords gib-blood r_blood_gibs burst gibs corpse v_ragdoll shootable-corpse
// ge:skill render shooter labs
// ge:test tests/detail_decals_test.cpp
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>

#include "bsp/map.hpp"
#include "bsp/survey.hpp"
#include "camera/pose.hpp"
#include "camera/to_view.hpp"
#include "console/console.hpp"
#include "core/libm/libm.hpp"
#include "core/math.hpp"
#include "core/num_text.hpp"
#include "core/prng.hpp"
#include "detail/decals.hpp"
#include "gpu/device.hpp"
#include "gpu/target.hpp"
#include "lab/lab.hpp"
#include "shooters_edge/app/look.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/demos/timedemo.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/view/present.hpp"
#include "shooters_edge/client/view/view.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/client/world/world_models.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/profiles/game_profile.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace gl = ge::lab;
namespace br = ge::bsp;
namespace sh = ge::shooter;
namespace gr = ge::render;
namespace gd = ge::detail;
namespace pf = shooters_edge::profiles;
namespace num = ge::core::num;

constexpr double kDt = 1.0 / 30;    // the frames stepped and drawn
constexpr double kHitEvery = 0.45;  // s between the hits of the fight
constexpr double kFlyS = 0.5;       // the frames drawn before a picture, so the spray flies
constexpr double kDegToRad = 3.14159265358979 / 180;
constexpr double kWalkS = 3.5;  // the walk off out of the pool, s
constexpr double kWalkU = 56;   // its pace, units a second

std::string fixed(double v, int places) { return num::to_fixed(v, places); }

bool solid(const br::Map& m, float x, float y, float z) {
  const float q[3] = {x, y, z};
  return br::cell_at(m, q) == br::Cell::solid;
}

// Whether the segment from `a` to `b` (units) passes no solid.
bool clear(const br::Map& m, const float a[3], const float b[3]) {
  const float dx = b[0] - a[0], dy = b[1] - a[1], dz = b[2] - a[2];
  const float len = std::sqrt(dx * dx + dy * dy + dz * dz);
  const int steps = std::max(1, static_cast<int>(len / 4));
  for (int i = 0; i <= steps; i++) {
    const float f = static_cast<float>(i) / static_cast<float>(steps);
    if (solid(m, a[0] + dx * f, a[1] + dy * f, a[2] + dz * f)) return false;
  }
  return true;
}

// The floor under `p` (units): its height, false when none is within 128 units.
bool floor_at(const br::Map& m, float x, float y, float z, float* out) {
  if (solid(m, x, y, z)) return false;
  for (int i = 0; i < 128; i++) {
    const auto d = static_cast<float>(i);
    if (solid(m, x, y, z - d - 1)) {
      *out = z - d;
      return true;
    }
  }
  return false;
}

// THE SPOT: a player standing a step off a flat wall on a flat floor, and two eyes on him.
struct Eye {
  float at[3] = {0, 0, 0};
  float yaw = 0, pitch = 0;  // degrees, the map's: pitch positive down
};
struct Spot {
  float body[3] = {0, 0, 0};  // the player's origin (24 units over the floor)
  float wall_yaw = 0;         // the way from him to the wall, degrees
  Eye side, close, front;     // front: on the body, from where his shooter stands
  // `--at=button`: two eyes in one place behind the pool, the button beyond it: looking level at
  // the button, and tilted down at the floor past the pool (the button off the picture's top).
  Eye level, down;
};

Eye eye_on(const float from[3], const float target[3]) {
  Eye e;
  for (int k = 0; k < 3; k++) e.at[k] = from[k];
  const float dx = target[0] - from[0], dy = target[1] - from[1], dz = target[2] - from[2];
  e.yaw = static_cast<float>(ge::core::libm::atan2(dy, dx) / kDegToRad);
  e.pitch =
      static_cast<float>(ge::core::libm::atan2(-dz, std::sqrt(dx * dx + dy * dy)) / kDegToRad);
  return e;
}

// From each spawn of the map in turn, the ways round it: a wall 96 to 360 units off, flat across a
// body's width and height; the player 40 units off it on a floor as flat as the spawn's; an eye
// 130 units back off the line at 28 degrees and 56 units over the floor that sees him and the
// wall, and one 70 units off over the floor beside him. `pick` skips that many good spots.
bool find_spot(const br::Map& m, int pick, Spot& out) {
  for (const br::Entity& ent : m.entities) {
    const std::string& cls = ent.get("classname");
    if (cls != "info_player_deathmatch" && cls != "info_player_start" && cls != "info_player_coop")
      continue;
    float o[3];
    if (std::sscanf(ent.get("origin").c_str(), "%f %f %f", &o[0], &o[1], &o[2]) != 3) continue;
    float fz;
    if (!floor_at(m, o[0], o[1], o[2], &fz)) continue;
    for (int a = 0; a < 360; a += 15) {
      const float c = static_cast<float>(ge::core::libm::cos(a * kDegToRad)),
                  s = static_cast<float>(ge::core::libm::sin(a * kDegToRad));
      // The wall at the body's middle, and at its sides, knees and head.
      const auto wall_at = [&](float side, float up) {
        const float bx = o[0] - s * side, by = o[1] + c * side, bz = fz + up;
        for (int i = 0; i < 200; i++) {
          const auto d = static_cast<float>(2 * i);
          if (solid(m, bx + c * d, by + s * d, bz)) return d;
        }
        return 1e9f;
      };
      const float d = wall_at(0, 24);
      if (d < 96 || d > 360) continue;
      bool flat = true;
      for (const float side : {-24.f, 24.f})
        for (const float up : {8.f, 48.f}) flat = flat && std::fabs(wall_at(side, up) - d) < 4;
      if (!flat) continue;
      const float bx = o[0] + c * (d - 40), by = o[1] + s * (d - 40);
      float bz;
      if (!floor_at(m, bx, by, fz + 24, &bz) || std::fabs(bz - fz) > 2) continue;
      bool level = true;
      for (const float dx : {-24.f, 24.f})
        for (const float dy : {-24.f, 24.f}) {
          float z;
          level = level && floor_at(m, bx + dx, by + dy, fz + 24, &z) && std::fabs(z - fz) <= 2;
        }
      if (!level) continue;
      const float chest[3] = {bx, by, fz + 32};
      // The side eye: back along the line, turned off it.
      const float ra = static_cast<float>((a + 180 + 28) * kDegToRad);
      const float side_at[3] = {bx + 130 * static_cast<float>(ge::core::libm::cos(ra)),
                                by + 130 * static_cast<float>(ge::core::libm::sin(ra)), fz + 56};
      const float wall_spot[3] = {bx + c * 30, by + s * 30, fz + 20};
      if (solid(m, side_at[0], side_at[1], side_at[2]) || !clear(m, side_at, chest) ||
          !clear(m, side_at, wall_spot))
        continue;
      // The close eye: beside him either side (or back from him), over the floor, looking down
      // at his feet: the first in the clear.
      const float feet[3] = {bx + c * 8, by + s * 8, fz + 2};
      float close_at[3];
      bool close_ok = false;
      for (const int turn : {90, -90, 150, -150, 180})
        for (int step = 0; step <= 3 && !close_ok; step++)
          for (const float up : {34.f, 46.f}) {
            if (close_ok) break;
            const float dist = 60.0f + 20.0f * static_cast<float>(step);
            const float ca = static_cast<float>((a + turn) * kDegToRad);
            close_at[0] = bx + dist * static_cast<float>(ge::core::libm::cos(ca));
            close_at[1] = by + dist * static_cast<float>(ge::core::libm::sin(ca));
            close_at[2] = fz + up;
            close_ok = !solid(m, close_at[0], close_at[1], close_at[2]) && clear(m, close_at, feet);
          }
      if (!close_ok) continue;
      if (pick-- > 0) continue;
      out.body[0] = bx, out.body[1] = by, out.body[2] = fz + 24;
      out.wall_yaw = static_cast<float>(a);
      const float look_at[3] = {bx + c * 14, by + s * 14, fz + 18};
      out.side = eye_on(side_at, look_at);
      out.close = eye_on(close_at, feet);
      // The front eye: off his chest the way he faces, a little to the side.
      const float fa = static_cast<float>((a + 180 + 28 + 20) * kDegToRad);
      float front_at[3] = {bx + 60 * static_cast<float>(ge::core::libm::cos(fa)),
                           by + 60 * static_cast<float>(ge::core::libm::sin(fa)), fz + 40};
      const float mid[3] = {bx, by, fz + 30};
      if (solid(m, front_at[0], front_at[1], front_at[2]) || !clear(m, front_at, mid))
        for (int k = 0; k < 3; k++) front_at[k] = side_at[k];
      out.front = eye_on(front_at, mid);
      return true;
    }
  }
  return false;
}

// Where the pieces of the torn bodies lie or fly, engine m.
std::vector<ge::core::Vec3> torn_pieces(const cl::WorldModels& wm) {
  std::vector<ge::core::Vec3> out;
  for (const cl::Fallen& b : wm.fallen.bodies.bodies)
    for (int32_t p = 0; b.used && b.burst && p < b.corpse.parts; ++p)
      if (b.corpse.island[size_t(p)] == p)
        out.push_back(cl::out_of_body(b, b.corpse.part[size_t(p)].at.p));
  return out;
}

// `--at=button`: the map's wall buttons in turn (func_button, a brush model): the side it shows
// (of the four, the one open a few units past its face with the wall behind it), the pool
// kButtonPool units out from it on a level floor, and the eyes kButtonEye units further out at a
// standing player's eye height (46 over the floor), looking at the button level and kButtonDown
// degrees down. `pick` skips that many good buttons.
constexpr float kButtonPool = 64;
constexpr float kButtonEye = 112;
constexpr float kButtonDown = 42;
bool find_button(const br::Map& m, int pick, Spot& out) {
  for (const br::Entity& ent : m.entities) {
    if (ent.get("classname") != "func_button") continue;
    const std::string& model = ent.get("model");
    if (model.size() < 2 || model[0] != '*') continue;
    const int index = std::atoi(model.c_str() + 1);
    if (index <= 0 || index >= static_cast<int>(m.models.size())) continue;
    const br::Model& b = m.models[static_cast<size_t>(index)];
    const float mid[3] = {0.5f * (b.mins[0] + b.maxs[0]), 0.5f * (b.mins[1] + b.maxs[1]),
                          0.5f * (b.mins[2] + b.maxs[2])};
    for (int a = 0; a < 360; a += 90) {
      const float c = static_cast<float>(ge::core::libm::cos(a * kDegToRad)),
                  sn = static_cast<float>(ge::core::libm::sin(a * kDegToRad));
      const float half = std::fabs(c) * 0.5f * (b.maxs[0] - b.mins[0]) +
                         std::fabs(sn) * 0.5f * (b.maxs[1] - b.mins[1]);
      const float face[3] = {mid[0] + c * (half + 8), mid[1] + sn * (half + 8), mid[2]};
      const float back[3] = {mid[0] - c * (half + 8), mid[1] - sn * (half + 8), mid[2]};
      if (solid(m, face[0], face[1], face[2]) || !solid(m, back[0], back[1], back[2])) continue;
      float fz;
      const float px = mid[0] + c * (half + kButtonPool), py = mid[1] + sn * (half + kButtonPool);
      if (!floor_at(m, px, py, mid[2], &fz) || mid[2] - fz > 96) continue;
      bool level = true;
      for (const float d : {-24.f, 24.f, kButtonEye}) {
        float z;
        level =
            level && floor_at(m, px + c * d, py + sn * d, fz + 24, &z) && std::fabs(z - fz) <= 2;
      }
      if (!level) continue;
      const float eye[3] = {px + c * kButtonEye, py + sn * kButtonEye, fz + 46};
      if (solid(m, eye[0], eye[1], eye[2]) || !clear(m, eye, face)) continue;
      if (pick-- > 0) continue;
      out.body[0] = px, out.body[1] = py, out.body[2] = fz + 24;
      out.wall_yaw = static_cast<float>(a + 180);  // from the pool toward the button
      const float button[3] = {face[0], face[1], mid[2]};
      out.level = eye_on(eye, button);
      out.level.pitch = 0;
      out.down = out.level;
      out.down.pitch = kButtonDown;
      out.side = out.close = out.front = out.level;
      return true;
    }
  }
  return false;
}

// THE CPU HALF: every blood kind's look through its life.
void cpu_half(gl::Lab& lab) {
  gl::LabTable t{"the blood's look by its age (engine/detail's look_at)",
                 {"kind", "age (s)", "r", "g", "b", "opacity", "gloss"},
                 {}};
  for (int k = 0; k < gd::kDecalKinds; k++) {
    const auto kind = static_cast<gd::DecalKind>(k);
    const gd::DecalKindSpec& spec = gd::decal_spec(kind);
    if (spec.name.find("blood") == std::string_view::npos) continue;
    for (const double age : {0.0, 2.0, 10.0, 30.0, 60.0, 90.0, 110.0}) {
      const gd::DecalLook l = gd::look_at(kind, age);
      t.rows.push_back({std::string(spec.name), fixed(age, 0), fixed(l.r, 3), fixed(l.g, 3),
                        fixed(l.b, 3), fixed(l.opacity, 2), fixed(l.gloss, 2)});
      lab.metric(std::string(spec.name) + ".r@" + fixed(age, 0), l.r, "linear");
    }
  }
  lab.table(t);
}

void run(gl::Lab& lab) {
  if (lab.arg("game").empty()) {
    cpu_half(lab);
    return;
  }
  std::string error;
  const pf::GameProfile* game = pf::find_game(lab.arg("classic"));
  if (game == nullptr) {
    lab.fail("se-blood: no classic game " + lab.arg("classic"),
             "Pass --classic=q1 or q2. Skill: shooter.");
    return;
  }
  const cl::GameAdapter& adapter = cl::adapter_of(*game);
  const ge::classic::content::Profile& content = pf::content_of(*game);
  cl::SearchPath files;
  if (!cl::open_game_dir(lab.arg("game"), std::string(content.base_dir), files, error, content)) {
    lab.fail("se-blood: " + error, "Pass --game=<the folder holding " +
                                       std::string(content.base_dir) + ">. Skill: shooter.");
    return;
  }
  std::string map_name = lab.arg("map");
  if (map_name.empty()) map_name = lab.arg("classic") == "q2" ? "q2dm1" : "dm3";
  std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, map_name, error);
  if (!map) {
    lab.fail("se-blood: " + error, "Pass --map=<a map of the game's packs>. Skill: shooter.");
    return;
  }
  Spot spot;
  const bool at_button = lab.arg("at") == "button";
  if (at_button) {
    if (!find_button(map->bsp.map, static_cast<int>(lab.arg_num("spot")), spot)) {
      lab.fail("se-blood: " + map_name + " has no wall button with a level floor before it",
               "Pass another --map (e1m1 has several) or a lower --spot. Skill: shooter.");
      return;
    }
  } else if (!find_spot(map->bsp.map, static_cast<int>(lab.arg_num("spot")), spot)) {
    lab.fail("se-blood: " + map_name + " has no spawn a step from a flat wall",
             "Pass another --map or a lower --spot. Skill: shooter.");
    return;
  }
  lab.note("the body at " + fixed(spot.body[0], 0) + "," + fixed(spot.body[1], 0) + "," +
           fixed(spot.body[2], 0) + ", the wall at yaw " + fixed(spot.wall_yaw, 0));
  ge::quakec::Progs progs;
  if (!cl::baseline_progs(progs, error)) {
    lab.fail("se-blood: the baseline mod: " + error, "Read the reason above. Skill: quakec.");
    return;
  }
  cl::ListenOptions lo = shooters_edge::net::listen_options();
  lo.console = {"deathmatch 1"};
  cl::Listen l;
  if (!cl::listen_start(l, progs, std::move(map), lo, error)) {
    lab.fail("se-blood: " + error, "Read the reason above. Skill: shooter.");
    return;
  }
  for (int i = 0; i < 20; i++) cl::listen_frame(l, {});
  auto device = ge::gpu::create_device({.label = "se-blood", .validation = 1});
  if (!device) {
    lab.note("no GPU device: no pictures (install Mesa's Vulkan drivers; skill: gpu)");
    return;
  }
  const uint32_t w = static_cast<uint32_t>(lab.arg_num("width")),
                 h = static_cast<uint32_t>(lab.arg_num("height"));
  shooters_edge::look::Picture look;
  ge::console::Console con;
  shooters_edge::look::add_picture_cvars(con, look);
  con.execute(lab.cvars());
  // The pieces a burst throws: the baseline mod precaches no gibs, so the draw gets them added.
  std::vector<std::string> models = l.server->models;
  static const char* const kGibs[][2] = {
      {"progs/gib1.mdl", "models/objects/gibs/sm_meat/tris.md2"},
      {"progs/gib2.mdl", "models/objects/gibs/arm/tris.md2"},
      {"progs/gib3.mdl", "models/objects/gibs/leg/tris.md2"},
      {"progs/h_player.mdl", "models/objects/gibs/head2/tris.md2"}};
  if (lab.arg_num("burst") > 0)
    for (const auto& gib : kGibs) models.emplace_back(gib[lab.arg("classic") == "q2" ? 1 : 0]);
  cl::WorldDrawPtr world =
      cl::create_world_draw(*device, files, *l.map, w, h, wgpu::TextureFormat::RGBA8Unorm, look, {},
                            error, {models, {}, {}}, adapter);
  if (!world) {
    lab.fail("se-blood: " + error, "Read the gpu: lines above. Skill: render.");
    return;
  }
  ge::gpu::Target out = ge::gpu::create_target(*device, "se-blood.final", w, h);
  cl::ViewState shown;
  cl::FxScene scene;
  cl::fx_scene(l, shown, scene);
  scene.own = 0;  // no player of the eye's: each hit's blow from the eye
  scene.bodies.clear();
  // Before a button the map's own things stay (the button is a brush model of them), the players
  // taken out; by a spawn none.
  if (at_button)
    std::erase_if(scene.models,
                  [](const cl::Placed& p) { return p.entity >= 1 && p.entity <= 32; });
  else
    scene.models.clear();
  cl::Placed body;
  body.entity = 2;
  body.modelindex = l.server->sv.edicts[1].modelindex;
  body.frame = 12;  // standing
  body.origin = {spot.body[0], spot.body[1], spot.body[2]};
  body.angles = {0, spot.wall_yaw + 180 + 28, 0};  // facing the side eye's way
  body.top = 4;
  body.bottom = 12;
  // `--corpse=1`: he dies at the start, the first two frames of a death run, then lies as he fell.
  const bool corpse = lab.arg_num("corpse") > 0;
  int death_first = -1, death_second = -1;
  if (corpse) {
    const cl::WorldModels& wm = cl::world_models(*world);
    if (body.modelindex > 0 && size_t(body.modelindex) < wm.kinds.size()) {
      const std::vector<uint8_t>& steps = wm.kinds[size_t(body.modelindex)].death_step;
      for (size_t f = 0; f + 1 < steps.size() && death_first < 0; ++f)
        if (steps[f] == 1 && steps[f + 1] == 2) death_first = int(f), death_second = int(f + 1);
    }
    if (death_first < 0) {
      lab.fail("se-blood: the player's model has no death run to fall from",
               "Pass a --game whose player model has its death frames. Skill: shooter.");
      return;
    }
    body.frame = death_first;
  }
  // He is the first model (the walk below moves scene.models[0]); without him, no model is.
  const bool bleeding = body.modelindex > 0 && lab.arg("body") != "0";
  if (bleeding) scene.models.insert(scene.models.begin(), body);
  const double yaw = (spot.wall_yaw + 180 + 28) * kDegToRad;
  const float face[2] = {static_cast<float>(ge::core::libm::cos(yaw)),
                         static_cast<float>(ge::core::libm::sin(yaw))};
  const std::string weapon = lab.arg("weapon");
  scene.staged_by = weapon == "nail"  ? shooters_edge::effects::BloodBy::nail
                    : weapon == "axe" ? shooters_edge::effects::BloodBy::blade
                                      : shooters_edge::effects::BloodBy::pellet;
  // The shooter: in front of him (an axe's at arm's length), at his eyes' height.
  const float reach = weapon == "axe" ? 40.0f : 300.0f;
  scene.staged_from = {spot.body[0] + face[0] * reach, spot.body[1] + face[1] * reach,
                       spot.body[2] + 22};
  // The walk off: away from the wall, turned off the side eye's line.
  const double walk_s = lab.arg_num("walk");
  // The first way off on a level floor the whole walk long.
  double walk_yaw = spot.wall_yaw + 180 - 60;
  for (const double turn : {-60.0, 60.0, -100.0, 100.0, 0.0}) {
    const double a = (spot.wall_yaw + 180 + turn) * kDegToRad;
    const float c = static_cast<float>(ge::core::libm::cos(a)),
                sn = static_cast<float>(ge::core::libm::sin(a));
    bool level = true;
    for (int i = 0; i * 8 <= kWalkU * kWalkS + 32 && level; i++) {
      const auto d = static_cast<float>(8 * i);
      float z;
      level =
          floor_at(l.map->bsp.map, spot.body[0] + c * d, spot.body[1] + sn * d, spot.body[2], &z) &&
          std::fabs(z - (spot.body[2] - 24)) <= 2;
    }
    if (!level) continue;
    walk_yaw = spot.wall_yaw + 180 + turn;
    break;
  }
  const double wa = walk_yaw * kDegToRad;
  const float walk[2] = {static_cast<float>(ge::core::libm::cos(wa)),
                         static_cast<float>(ge::core::libm::sin(wa))};
  // Once he has walked off, the close eye looks down his prints from over where he stood.
  const float half = static_cast<float>(kWalkU * kWalkS * 0.5);
  const float tread_mid[3] = {spot.body[0] + walk[0] * half, spot.body[1] + walk[1] * half,
                              spot.body[2] - 22};
  const float tread_from[3] = {spot.body[0] - walk[0] * 16, spot.body[1] - walk[1] * 16,
                               spot.body[2] + 60};
  const Eye tread_eye = eye_on(tread_from, tread_mid);
  const bool q2 = lab.arg("classic") == "q2";
  std::vector<cl::Effect> effects;
  cl::FxState fx_state;
  cl::read_fx_palette(files, fx_state.palette);  // the pieces' trails take their reds from it
  cl::FxFrame fx;
  const auto pose_of = [](const Eye& e) {
    ge::camera::Pose p;
    p.eye = cl::engine_point({e.at[0], e.at[1], e.at[2]});
    p.yaw = cl::engine_heading(e.yaw);
    p.pitch = cl::engine_pitch(e.pitch);
    p.fov_y = 1.2;
    return p;
  };
  scene.pose = pose_of(spot.side);
  const double fight_s = lab.arg_num("fight");
  const std::vector<double> moments = lab.arg_nums("moments");
  ge::core::Rng rng = ge::core::make_rng(38);
  double t = 0, next_hit = 0;
  const auto draw = [&](const Eye& e) {
    gr::FrameView view = cl::frame_view(l, shown, 0, t, 0);
    ge::camera::to_frame_view(pose_of(e), view);
    view.time_s = t;
    cl::draw_world(*device, *world, view, fx, nullptr, kDt, {}, out.view);
  };
  const auto grab = [&]() {
    const ge::gpu::Image img = ge::gpu::read_now(*device, out);
    return gl::Picture{static_cast<int>(img.width), static_cast<int>(img.height), img.rgba};
  };
  gl::LabTable marks{"the marks on the walls and the floor at each moment",
                     {"t (s)", "kind", "live", "largest (m)"},
                     {}};
  const std::vector<std::pair<std::string, std::string>> inputs = {
      {"map", map_name},
      {"game", lab.arg("classic")},
      {"fight", fixed(fight_s, 0) + " s"},
      {"weapon", weapon}};
  const int frames_timed = std::clamp(static_cast<int>(lab.arg_num("time")), 0, 2000);
  size_t next = 0;
  // `--burst=S`: at S s the body bursts into pieces (a rocket from the shooter's side), its gibs
  // and head flung apart as the game throws them (sideways up to 200 units a second, up 200 to
  // 300, pushed on away from the blast), falling to the floor (r_blood_gibs paints their blood).
  const double burst_s = lab.arg_num("burst");
  const double blast_s = corpse ? lab.arg_num("blast") : 0;
  std::vector<sh::Vec3f> blasts;
  struct Piece {
    cl::Placed m;
    float v[3];
  };
  std::vector<Piece> pieces;
  const auto model_of = [&](std::string_view a, std::string_view b) {
    const auto& names = models;
    for (size_t i = 1; i < names.size(); ++i)
      if (names[i] == a || names[i] == b) return static_cast<int>(i);
    return 0;
  };
  while (next < moments.size()) {
    t += kDt;
    // The fight: a hit every kHitEvery s, on the chest or the belly, one to three pellets.
    if (t <= fight_s && t >= next_hit && torn_pieces(cl::world_models(*world)).empty()) {
      cl::Effect e;
      e.kind = cl::EffectKind::blood;
      e.code = 12;
      e.count = weapon == "pellet" ? ge::core::int_in(rng, 1, 3) : 1;
      e.at = {spot.body[0] + static_cast<float>(ge::core::range(rng, -6, 6)),
              spot.body[1] + static_cast<float>(ge::core::range(rng, -6, 6)),
              spot.body[2] + static_cast<float>(corpse ? ge::core::range(rng, -20, -14)
                                                       : ge::core::range(rng, -12, 14))};
      effects.push_back(e);
      if (weapon == "rail") {  // a rail's slug through him and on to the wall behind
        const sh::Vec3f past = e.at + (e.at - scene.staged_from) * 2.0f;
        const ge::camera::Vec3 a = cl::engine_point(scene.staged_from), b = cl::engine_point(past);
        cl::SlugLine slug;
        slug.from[0] = a.x, slug.from[1] = a.y, slug.from[2] = a.z;
        slug.to[0] = b.x, slug.to[1] = b.y, slug.to[2] = b.z;
        slug.t = t;
        fx_state.slugs.push_back(slug);
      }
      next_hit += kHitEvery;
    }
    if (corpse && bleeding && pieces.empty())
      scene.models[0].frame = t < 0.1 ? death_first : death_second;
    if (blast_s > 0 && t >= blast_s && scene.explosions.empty()) {
      // Between him and the wall, so his pieces fly out into the room.
      blasts.push_back(
          {spot.body[0] - face[0] * 24, spot.body[1] - face[1] * 24, spot.body[2] - 16});
      scene.explosions = blasts;
    }
    if (burst_s > 0 && pieces.empty() && t >= burst_s) {
      // A living body gibbed outright (a rocket's kill), and Quake II's own dead: the body's
      // entity turns into its head and the gibs come new beside it (with v_ragdoll the client
      // claims them and tears the body itself, a living one from the pose it stood in).
      if (!corpse && scene.explosions.empty()) {
        blasts.push_back(
            {spot.body[0] - face[0] * 24, spot.body[1] - face[1] * 24, spot.body[2] - 4});
        scene.explosions = blasts;
      }
      if (bleeding && (q2 || !corpse)) {
        scene.models[0].modelindex = model_of(kGibs[3][0], kGibs[3][1]);
        scene.models[0].bleeds = true;
      } else if (bleeding) {
        scene.models.erase(scene.models.begin());
      }
      for (int i = 0; i < (corpse && q2 ? 3 : 5); ++i) {
        Piece p;
        p.m.entity = 200 + i;
        const int kind = i < 3 ? 0 : std::min(i, 3);  // the three flung at the wall: small ones
        p.m.modelindex = model_of(kGibs[kind][0], kGibs[kind][1]);
        p.m.bleeds = true;  // its gib bit: it bleeds whatever its file says
        p.m.origin = {spot.body[0], spot.body[1], spot.body[2]};
        p.v[0] = static_cast<float>(ge::core::range(rng, -150, 150)) - face[0] * 60;
        p.v[1] = static_cast<float>(ge::core::range(rng, -150, 150)) - face[1] * 60;
        p.v[2] = static_cast<float>(ge::core::range(rng, 220, 320));
        if (i < 3) {  // three small ones flung hard at the wall: they may stick there
          const double at_wall = spot.wall_yaw * kDegToRad;
          p.v[0] = static_cast<float>(ge::core::libm::cos(at_wall) * 260);
          p.v[1] = static_cast<float>(ge::core::libm::sin(at_wall) * 260);
          p.v[2] = static_cast<float>(ge::core::range(rng, 120, 200));
        }
        if (p.m.modelindex > 0) pieces.push_back(p);
      }
      if (pieces.empty()) {
        lab.fail("se-blood: the game's files hold no gib model to burst into",
                 "Pass a --game whose packs hold the gibs (the full game or the shareware pack). "
                 "Skill: shooter.");
        return;
      }
      for (const Piece& p : pieces) scene.models.push_back(p.m);
    }
    for (Piece& p : pieces) {  // falling until it lies on the floor
      p.v[2] -= static_cast<float>(800 * kDt);
      const auto step = static_cast<float>(kDt);
      const float nx = p.m.origin.x + p.v[0] * step, ny = p.m.origin.y + p.v[1] * step;
      if (solid(l.map->bsp.map, nx, ny, p.m.origin.z)) {
        p.v[0] = p.v[1] = 0;  // into a wall: it drops off it as the game's piece does
      }
      p.m.origin = {p.m.origin.x + p.v[0] * step, p.m.origin.y + p.v[1] * step,
                    p.m.origin.z + p.v[2] * step};
      if (p.m.origin.z < spot.body[2] - 20) {
        p.m.origin.z = spot.body[2] - 20;
        p.v[0] = p.v[1] = p.v[2] = 0;
      }
      for (cl::Placed& m : scene.models)
        if (m.entity == p.m.entity) m.origin = p.m.origin;
    }
    // Walking off out of the pool, his run's frames playing.
    if (walk_s > 0 && t >= walk_s && t < walk_s + kWalkS && bleeding) {
      cl::Placed& b = scene.models[0];
      b.origin.x += walk[0] * static_cast<float>(kWalkU * kDt);
      b.origin.y += walk[1] * static_cast<float>(kWalkU * kDt);
      b.angles.y = static_cast<float>(walk_yaw);
      b.frame = (q2 ? 40 : 6) + static_cast<int>((t - walk_s) * 10) % 6;
    } else if (walk_s > 0 && t >= walk_s + kWalkS && bleeding) {
      scene.models[0].frame = 12;
    }
    scene.effects = effects;
    scene.pose = pose_of(spot.side);
    fx_state.on = cl::fx_switches(look);
    fx_state.on.lerp = {};  // a staged scene: no server's states to draw between
    fx_state.models = &cl::world_models(*world);
    cl::step_fx(scene, fx_state, t, kDt, fx);
    const double at = moments[next];
    if (t + kFlyS >= at) draw(spot.side);  // the spray in flight up to the picture
    if (t + 1e-9 < at) continue;
    const std::string when = fixed(at, 1) + " s";
    if (corpse) {  // the burst's pieces: how many fly or lie, and how far from where he lay
      const std::vector<ge::core::Vec3> torn = torn_pieces(cl::world_models(*world));
      const int live = int(torn.size());
      double far = 0;
      const ge::camera::Vec3 lay = cl::engine_point({spot.body[0], spot.body[1], spot.body[2]});
      for (const ge::core::Vec3& at_piece : torn)
        far = std::max(far, ge::core::hypot(at_piece.x - lay.x, at_piece.z - lay.z));
      lab.metric("pieces@" + fixed(at, 1), live, "count", gl::Det::measured);
      lab.metric("pieces.farthest@" + fixed(at, 1), far, "m", gl::Det::measured);
      // The pieces' own picture: from the side eye, turned onto their middle wherever they flew.
      if (live > 0) {
        double mid[3] = {0, 0, 0};
        for (const ge::core::Vec3& at_piece : torn) {
          mid[0] += at_piece.x / live;
          mid[1] += at_piece.z / live;
          mid[2] += at_piece.y / live;
        }
        const float unit = static_cast<float>(ge::bsp::kUnitM);
        const float target[3] = {static_cast<float>(mid[0]) / unit,
                                 static_cast<float>(mid[1]) / unit,
                                 static_cast<float>(mid[2]) / unit};
        const Eye e = eye_on(spot.side.at, target);
        draw(e);
        draw(e);
        std::string caption = "A dead player shot on ";
        caption.append(map_name).append(" until he burst (v_ragdoll), ").append(when);
        caption.append(
            " after the first hit, from beside the line of fire turned onto where his "
            "pieces flew.");
        lab.shot({"pieces-" + std::to_string(next), "THE BURST'S PIECES AT " + when, caption,
                  "each piece its own size and turn, flung by the blow that burst him, blood "
                  "where each one struck",
                  inputs},
                 grab(), gl::Det::measured);
      }
    }
    const bool fighting = at <= fight_s;
    // `--at=button`: the pool before the button, level and tilted down from one place.
    for (int cam = 0; at_button && cam < 2; cam++) {
      draw(cam == 0 ? spot.level : spot.down);
      draw(cam == 0 ? spot.level : spot.down);
      lab.shot({std::string(cam == 0 ? "level-" : "down-") + std::to_string(next),
                cam == 0 ? "THE POOL BEFORE THE BUTTON, LOOKING LEVEL AT " + when
                         : "THE POOL BEFORE THE BUTTON, LOOKING DOWN AT " + when,
                "A pool of blood " + fixed(kButtonPool, 0) + " units out from a wall button on " +
                    map_name + ", seen from " + fixed(kButtonEye, 0) + " units further out at " +
                    (cam == 0 ? std::string("eye height, looking level at the button.")
                              : "eye height, tilted " + fixed(kButtonDown, 0) +
                                    " degrees down: the button is off the picture's top."),
                cam == 0 ? "the button mirrored in the wet pool"
                         : "the button still mirrored in the pool though it is off the picture "
                           "(r_reflections_probe 1); with 0 the pool shows only its sheen",
                inputs},
               grab(), gl::Det::measured);
    }
    for (int cam = 0; !at_button && cam < 3; cam++) {
      Eye e = cam == 0 ? spot.side : cam == 1 ? spot.close : spot.front;
      if (cam == 1 && walk_s > 0 && at >= walk_s + kWalkS) e = tread_eye;
      if (cam == 2 && bleeding) {  // on him wherever he walked
        e.at[0] += scene.models[0].origin.x - spot.body[0];
        e.at[1] += scene.models[0].origin.y - spot.body[1];
      }
      draw(e);  // twice: the second frame mirrors the first (the reflections' last frame)
      draw(e);
      static const char* const kNames[] = {"side-", "pool-", "body-"};
      static const char* const kTitles[] = {"THE FIGHT'S BLOOD AT ", "THE POOL AT ",
                                            "HIS WOUNDS AT "};
      std::string caption = fighting ? "A player hit again and again on " : "A player hit for ";
      if (!fighting) caption.append(fixed(fight_s, 0)).append(" s on ");
      caption.append(map_name).append(", ").append(when).append(" after the first hit");
      caption.append(fighting ? ", " : ", the fight over, ");
      caption.append(cam == 0   ? "from beside the line of fire."
                     : cam == 1 ? "from close over the floor."
                                : "from in front of him.");
      lab.shot({std::string(kNames[cam]) + std::to_string(next), kTitles[cam] + when, caption,
                cam == 0   ? "spatter on the wall behind him, drips running down it, a pool "
                             "gathering under him; darker as it dries"
                : cam == 1 ? "the pool's edge and its gloss mirroring the room while wet, "
                             "matte and near black once dried; his prints walking off"
                           : "each wound's soaked patch, the blood run down his clothes from it, "
                             "darker as it dries",
                inputs},
               grab(), gl::Det::measured);
    }
    // THE COST (`--time=N`): N frames of this moment from the side and from over the pool, the
    // GPU's span and each pass's median, so a change to the blood's drawing is priced on a scene
    // that holds still (a played fight's blood differs run to run).
    if (frames_timed > 0) {
      for (int cam = 0; cam < 2; cam++) {
        const Eye& e =
            at_button ? (cam == 0 ? spot.level : spot.down) : (cam == 0 ? spot.side : spot.close);
        cl::PassTimes p;
        // Each frame waited for, so its timestamps are read back (one frame late) before the next.
        const auto drawn = [&] {
          draw(e);
          ge::gpu::wait(*device, device->queue.OnSubmittedWorkDone(
                                     wgpu::CallbackMode::WaitAnyOnly,
                                     [](wgpu::QueueWorkDoneStatus, wgpu::StringView) {}));
        };
        for (int k = 0; k < 4; k++) drawn();  // warm, and the other eye's frames read out
        for (int k = 0; k < frames_timed; k++) {
          drawn();
          cl::record_span(*world, p);
        }
        const std::string id =
            std::string(at_button ? (cam == 0 ? "level" : "down") : (cam == 0 ? "side" : "pool")) +
            "@" + fixed(at, 0);
        if (p.span_ms.empty()) {
          lab.note("cost: this GPU has no timestamp queries: nothing timed");
          break;
        }
        lab.metric("cost." + id + ".span", cl::median_of(p.span_ms), "ms", gl::Det::measured);
        for (const auto& [pass, ms] : p.pass_ms)
          lab.metric(std::string("cost.").append(id).append(".").append(pass), cl::median_of(ms),
                     "ms", gl::Det::measured);
        lab.note("cost " + id + ": " + cl::span_report(p));
      }
    }
    for (int k = 0; k < gd::kDecalKinds; k++) {
      const gd::DecalKindSpec& spec = gd::decal_spec(static_cast<gd::DecalKind>(k));
      if (spec.name.find("blood") == std::string_view::npos) continue;
      int live = 0;
      double largest = 0;
      for (const gd::Decal& d : fx_state.marks.decals) {
        if (!d.live || static_cast<int>(d.kind) != k) continue;
        if (gd::look_of(d, t).opacity <= 0) continue;
        live++;
        largest = std::max(largest, std::max(d.size_m, d.length_m));
      }
      marks.rows.push_back(
          {fixed(at, 1), std::string(spec.name), std::to_string(live), fixed(largest, 2)});
    }
    next++;
  }
  lab.table(marks, gl::Det::measured);
}

const gl::LabSpec kSpec{
    "se-blood",
    gl::LabKind::scenario,
    "game:shooters_edge",
    "the blood a fight leaves on a real map (client/effects/world_fx_blood.cpp, engine/detail's "
    "decals, "
    "render/marks.hpp) over time, drawn by client/world/world_draw.hpp",
    "render",
    "Does a fight's blood spatter the wall, run down it, gather into a pool that mirrors the "
    "room while wet, and darken as it dries?",
    {
        {"game", "", "the folder holding the game's packs (id1, baseq2); empty: the CPU half"},
        {"classic", "q1", "with --game: the game (q1 or q2)"},
        {"map", "", "with --game: the map (empty: dm3, or q2dm1)"},
        {"at", "spawn",
         "with --game: spawn (a player a step off a wall by a spawn) or button (the pool before "
         "a wall button, seen level and tilted down: the reflections off the screen)"},
        {"spot", "0", "with --game: skip this many spots found (spawns, or buttons)"},
        {"body", "1", "with --game: 0 draws no player where the blood comes from"},
        {"fight", "15", "with --game: seconds the player is hit"},
        {"moments", "0.4,4,10,16,22,45,100", "with --game: the pictures, s from the first hit"},
        {"weapon", "pellet", "with --game: the blow (pellet, nail: through him, axe)"},
        {"walk", "17", "with --game: s at which he walks off out of the pool (0: he stays)"},
        {"burst", "0",
         "with --game: s at which he bursts into pieces, their blood by r_blood_gibs (0: never; "
         "pass --fight=0 --walk=0 to see the burst's blood alone)"},
        {"corpse", "0",
         "with --game: 1 kills him at the start, so the hits are shots into his dead body, "
         "which bursts by v_ragdoll"},
        {"blast", "0",
         "with --game --corpse=1: s at which a rocket goes off between him and the wall (0: none)"},
        {"width", "960", "with --game: the frame's width, px"},
        {"height", "540", "with --game: the frame's height, px"},
        {"time", "0",
         "with --game: N frames timed at each moment from the side and over the "
         "pool: the GPU's span and each pass's median (cost.<eye>@<s>.<pass>)"},
    },
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
