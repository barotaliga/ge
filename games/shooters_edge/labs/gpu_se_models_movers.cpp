// LAB `se-models`, THE MAP'S MOVING PARTS AND ITS WATER: the map's own moving brush models (a
// lift lowered and raised, a door shut and open, moved by the server's entity holding "*N"), and
// its pools from above and from under the surface. The lab's run and its command line are in
// gpu_se_models_lab.cpp.
//
// ge:summary Lab se-models' part: the map's lifts and doors moved, and its pools seen
// ge:keywords lab se-models movers lift door brush-models place_brushes liquids pools under-water
// ge:skill shooter render labs
#include "shooters_edge/labs/gpu_se_models.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <vector>
#include "assets/image.hpp"
#include "assets/iqm.hpp"
#include "assets/test_model.hpp"
#include "assets/tga.hpp"
#include "bsp/app/draw_data.hpp"
#include "bsp/read.hpp"
#include "bsp/write.hpp"
#include "console/console.hpp"
#include "core/libm/libm.hpp"
#include "gpu/device.hpp"
#include "gpu/target.hpp"
#include "lab/lab.hpp"
#include "lab/labs/explosion_scene.hpp"
#include "lab/labs/liquid_scene.hpp"
#include "morph/write.hpp"
#include "shooter/trace.hpp"
#include "shooters_edge/app/effects.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/view/present.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/client/world/world_models.hpp"
#include "shooters_edge/games/q1/net/qw_game.hpp"
#include "shooters_edge/games/q1/server/qc_server.hpp"
#include "shooters_edge/labs/warp_film.hpp"
#include "shooters_edge/server/baseline_mod.hpp"
#include "shooters_edge/server/rules_world.hpp"
#include "vfs/pak.hpp"

namespace shooters_edge::labs::models_lab {
namespace {
namespace gl = ge::lab;
namespace cl = shooters_edge::client;
namespace sh = ge::shooter;
namespace br = ge::bsp;
namespace ba = ge::bsp::app;
namespace ls = ge::lab::liquid_scene;
namespace es = ge::lab::explosion_scene;
namespace lm = ge::core::libm;
}  // namespace

void shoot_movers(Scene& s) {
  auto& lab = s.lab;
  auto& l = s.l;
  auto& world = s.world;
  auto& progs = s.progs;
  auto& shown = s.shown;
  auto& fx_state = s.fx_state;
  auto& fx = s.fx;
  auto& t = s.t;
  const auto& map_name = s.map_name;
  const auto& base = s.base;
  const auto& open_line = s.open_line;
  const auto& shoot = s.shoot;
  // The map's own moving brush models: a lift where the mod lowered it at spawn and raised, a door
  // shut and open. The server's entity holding "*N" moves its faces (place_brushes).
  const auto vector_field = [&](int e, const char* name, sh::Vec3f& out_v) {
    const ge::quakec::Def* def = ge::quakec::find_field(progs, name);
    if (def == nullptr) return false;
    float c[3];
    for (int q = 0; q < 3; q++)
      c[q] = std::bit_cast<float>(*ge::quakec::entity_field(
          shooters_edge::server::qc_of(*l.rules)->q.vm, e, def->offset + uint32_t(q)));
    out_v = {c[0], c[1], c[2]};
    return true;
  };
  struct Mover {
    const char* classname;
    const char* field;  // the place it moves to for the second picture
    const char* id[2];
    const char* title[2];
    const char* caption;
    const char* look_for;
  };
  constexpr Mover kMovers[] = {
      {"func_plat",
       "pos1",
       {"lift-down", "lift-up"},
       {"A LIFT, LOWERED", "THE SAME LIFT, UP"},
       "A lift (a plat of the map's own brushes) where the mod lowers it at spawn, then at the top "
       "of its ride: its faces drawn where the server holds it.",
       "the lift's top level with the floor below it, then risen to the floor above"},
      {"func_door",
       "pos2",
       {"door-shut", "door-open"},
       {"A DOOR, SHUT", "THE SAME DOOR, OPEN"},
       "A door of the map's own brushes shut, then where the mod opens it to.",
       "the door filling its frame, then slid away showing the room behind"},
  };
  double movers_found = 0, turned_shot = 0;
  for (const Mover& mv : kMovers) {
    // The first of the class with a brush model the server placed and a clear view of it.
    int ent = -1;
    sh::Vec3f c{};
    float e[3];
    for (const ge::bsp::Entity& me_ent : world.entities) {
      if (me_ent.get("classname") != mv.classname) continue;
      const std::string& model = me_ent.get("model");
      if (model.empty() || model[0] != '*') continue;
      for (int q = 1; q < l.server->sv.num_edicts && ent < 0; q++) {
        const sh::Edict& ed = l.server->sv.edicts[size_t(q)];
        if (ed.free || ed.modelindex <= 0 || size_t(ed.modelindex) >= l.server->models.size() ||
            l.server->models[size_t(ed.modelindex)] != model)
          continue;
        // A door from its middle's height; a lift from above, at its top.
        const bool lift = std::string(mv.classname) == "func_plat";
        const sh::Vec3f mid{0.5f * (ed.absmin.x + ed.absmax.x), 0.5f * (ed.absmin.y + ed.absmax.y),
                            lift ? ed.absmax.z : 0.5f * (ed.absmin.z + ed.absmax.z)};
        for (int k = 0; k < 8 && ent < 0; k++) {
          const double a = k * 0.785398163397448;
          const float dx = float(lm::cos(a)), dy = float(lm::sin(a));
          const float dist = lift ? 128.0f : 160.0f, up = lift ? 96.0f : 40.0f;
          const sh::Vec3f eye{mid.x + dist * dx, mid.y + dist * dy, mid.z + up};
          const sh::Vec3f near{mid.x + 48 * dx, mid.y + 48 * dy, mid.z + (lift ? 8.0f : 0.0f)};
          if (open_line(eye, eye, 16) && open_line(eye, near, 0)) {
            ent = q;
            c = mid;
            e[0] = eye.x;
            e[1] = eye.y;
            e[2] = eye.z;
          }
        }
      }
      if (ent >= 0) break;
    }
    if (ent < 0) {
      lab.note(std::string("no ") + mv.classname + " on " + map_name + " with a clear view");
      continue;
    }
    movers_found++;
    ge::render::FrameView v = base;
    const float at_f[3] = {c.x, c.y, c.z};
    double eye[3], at[3];
    br::to_engine(e, eye);
    br::to_engine(at_f, at);
    for (int q = 0; q < 3; q++) v.eye[q] = eye[q];
    const double dx = at[0] - eye[0], dy = at[1] - eye[1], dz = at[2] - eye[2];
    v.heading = lm::atan2(dx, dz);
    v.pitch = lm::atan2(dy, std::sqrt(dx * dx + dz * dz));
    lab.note(std::string(mv.classname) + ": entity " + std::to_string(ent) + ", eye " +
             std::to_string(int(e[0])) + " " + std::to_string(int(e[1])) + " " +
             std::to_string(int(e[2])));
    const sh::Vec3f shut_origin = l.server->sv.edicts[size_t(ent)].origin;
    for (int stage = 0; stage < 2; stage++) {
      if (stage == 1) {
        sh::Vec3f to{};
        if (!vector_field(ent, mv.field, to)) break;
        l.server->sv.edicts[size_t(ent)].origin = to;
      }
      cl::step_fx(l, shown, fx_state, t + kFxSettle, 0, fx);
      shoot(mv.id[stage], mv.title[stage], mv.caption, mv.look_for, v);
    }
    if (std::string(mv.classname) != "func_door") continue;
    // The same door shut and turned by its angles, as a rotating model is (a swinging door, a
    // fan): the window turns a brush model about the map's origin, so the origin is moved to keep
    // the door's middle where it stood (yaw counter-clockwise from +x toward +y seen from above).
    sh::Edict& door = l.server->sv.edicts[size_t(ent)];
    const sh::Vec3f was_origin = door.origin, was_angles = door.angles;
    const double yaw = 20 * 3.14159265358979323846 / 180;
    const double cy = lm::cos(yaw), sy = lm::sin(yaw);
    const double mx = c.x - shut_origin.x, my = c.y - shut_origin.y;
    door.origin = {float(shut_origin.x + mx - (mx * cy - my * sy)),
                   float(shut_origin.y + my - (mx * sy + my * cy)), shut_origin.z};
    door.angles = {0, 20, 0};
    cl::step_fx(l, shown, fx_state, t + kFxSettle, 0, fx);
    shoot(
        "door-turned", "THE SAME DOOR, TURNED",
        "The shut door given a yaw of 20 degrees about its middle: the window draws a brush model "
        "turned by its entity's angles, as a rotating door or fan needs.",
        "the door swung 20 degrees across its frame, its faces lit as they now face", v);
    door.origin = was_origin;
    door.angles = was_angles;
    turned_shot = 1;
  }
  lab.metric("movers.shot", movers_found, "count");
  if (movers_found > 0) lab.metric("movers.turned", turned_shot, "count");

  // The map's liquids as the window draws them: each kind's largest pool from over its top, and
  // the water from under it (the window's own view under the surface).
  {
    ge::bsp::app::Pack mp;
    mp.bytes = l.map->file;
    mp.files.push_back({"maps/x.bsp", 0, static_cast<uint32_t>(l.map->file.size())});
    ge::bsp::app::Scene scene;
    const std::vector<uint8_t> grey(768, 128);  // the pools' shapes alone are read
    std::string err;
    if (!ge::bsp::app::load_scene(mp, mp.files[0].name, grey, &scene, &err))
      lab.note("the map's liquids not read: " + err);
    const struct {
      ge::bsp::app::Kind kind;
      const char* id;
      const char* title;
    } kLiquids[] = {{ge::bsp::app::kWater, "water", "THE WATER"},
                    {ge::bsp::app::kSlime, "slime", "THE SLIME"},
                    {ge::bsp::app::kLava, "lava", "THE LAVA"}};
    double pools = 0;
    for (const auto& lq : kLiquids) {
      const ge::bsp::app::LiquidPatch* best = nullptr;
      for (const ge::bsp::app::LiquidPatch& p : scene.liquids)
        if (p.kind == lq.kind && (best == nullptr || p.largest > best->largest)) best = &p;
      if (best == nullptr) {
        lab.note(std::string("no ") + lq.id + " on " + map_name);
        continue;
      }
      // Its top's middle in the file's units, then a clear eye over it looking across.
      const float top = float(best->level / br::kUnitM);
      const sh::Vec3f mid{float(best->centre[0] / br::kUnitM), float(best->centre[1] / br::kUnitM),
                          top};
      float e[3];
      bool found = false;
      for (const float dist : {96.0f, 64.0f, 32.0f}) {
        for (int k = 0; k < 8 && !found; k++) {
          const double a = k * 0.785398163397448;
          const sh::Vec3f eye{mid.x + dist * float(lm::cos(a)), mid.y + dist * float(lm::sin(a)),
                              top + 56};
          if (open_line(eye, eye, 8) && open_line(eye, {mid.x, mid.y, top + 4}, 0)) {
            e[0] = eye.x;
            e[1] = eye.y;
            e[2] = eye.z;
            found = true;
          }
        }
        if (found) break;
      }
      if (!found) {
        lab.note(std::string("no clear view over the ") + lq.id + " on " + map_name);
        continue;
      }
      pools++;
      const auto look_at = [&](const float from[3], const float to[3]) {
        ge::render::FrameView v = base;
        double eye[3], at[3];
        br::to_engine(from, eye);
        br::to_engine(to, at);
        for (int q = 0; q < 3; q++) v.eye[q] = eye[q];
        const double dx = at[0] - eye[0], dy = at[1] - eye[1], dz = at[2] - eye[2];
        v.heading = lm::atan2(dx, dz);
        v.pitch = lm::atan2(dy, std::sqrt(dx * dx + dz * dz));
        return v;
      };
      const float to[3] = {mid.x, mid.y, top};
      shoot(lq.id, lq.title,
            std::string("The map's largest pool of ") + lq.id +
                " from a little way off and over its top, as the window draws it.",
            "the surface moving and lit by the room, the walls round it in it", look_at(e, to));
      if (lq.kind != ge::bsp::app::kWater) continue;
      // Under it: halfway down to the pool's floor (at most a metre), looking across it.
      const sh::HullTrace down =
          sh::trace_move(l.server->sv, {mid.x, mid.y, top - 1}, {0, 0, 0}, {0, 0, 0},
                         {mid.x, mid.y, top - 512}, sh::kTraceNoMonsters, -1);
      const float depth = (top - 1) - down.endpos.z;
      lab.metric("water.depth", depth * br::kUnitM, "m");
      const float under_eye[3] = {mid.x - 24, mid.y - 24, top - std::min(depth * 0.5f, 40.0f)};
      const float across[3] = {mid.x + 64, mid.y + 64, under_eye[2] + 8};
      shoot("underwater", "UNDER THE WATER",
            "The same pool from under its top, looking across it: the view the player has when "
            "he swims.",
            "the room seen through the surface above, the colour and the haze of the water",
            look_at(under_eye, across));
    }
    lab.metric("liquids.shot", pools, "count");
  }
}

}  // namespace shooters_edge::labs::models_lab
