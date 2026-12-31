// LAB `se-models`, THE PLAYER'S SHADOW (M54): the player stood a pace from a torch on its wall
// (and again from a large flame), facing away from it, his own eyes looking down at the floor
// ahead where his shadow falls, and from the side; the classic look has none. Measured: how much
// darker the floor in the eyes' picture is with him there than with him gone. The lab's run and
// its command line are in gpu_se_models_lab.cpp.
//
// ge:summary Lab se-models' part: the player's shadow from a torch and a flame, measured
// ge:keywords lab se-models player-shadow torch flame shadow-darkness figure-shadow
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

void shoot_shadows(Scene& s) {
  auto& lab = s.lab;
  auto& device = s.device;
  auto& frame = s.frame;
  auto& out = s.out;
  auto& look = s.look;
  auto& l = s.l;
  auto& world = s.world;
  auto& placed = s.placed;
  auto& progs = s.progs;
  auto& shown = s.shown;
  auto& fx_state = s.fx_state;
  auto& fx = s.fx;
  auto& t = s.t;
  const auto& map_name = s.map_name;
  const int settle = s.settle;
  const auto& base = s.base;
  const auto& open_line = s.open_line;
  const auto& shoot = s.shoot;
  // THE PLAYER'S SHADOW (M54): the player stood a pace from a torch on its wall (and again from a
  // large flame), facing away from it, his own eyes looking down at the floor ahead where his
  // shadow falls, and from the side; the classic look has none. A wall torch is a small light
  // (a sharp shadow), a large flame a big one (a soft shadow). Measured: how much darker the floor
  // in the eyes' picture is with him there than with him gone.
  {
    const cl::PlayerState ps = cl::player_state(l);
    // The powers the `powered` view handed him taken back first: their glow lights the floor round
    // him, him drawn or not, and would wash out the shadow measured here.
    for (const char* f : {"super_damage_finished", "invincible_finished"}) {
      const ge::quakec::Def* def = ge::quakec::find_field(progs, f);
      if (def != nullptr)
        *ge::quakec::entity_field(shooters_edge::server::qc_of(*l.rules)->q.vm, ps.entity,
                                  def->offset) = std::bit_cast<uint32_t>(0.0f);
    }
    cl::listen_frame(l, {});
    t += kTic;
    cl::step_fx(l, shown, fx_state, t + kFxSettle, 0, fx);
    if (int(cl::field_named(l, ps.entity, "effects")) != 0)
      lab.note("shadow views: the player still glows (effects " +
               std::to_string(int(cl::field_named(l, ps.entity, "effects"))) + ")");
    sh::Edict& body = l.server->sv.edicts[size_t(ps.entity)];
    const sh::Vec3f was_at = body.origin, was_angles = body.angles;
    struct Lamp {
      const char* id;
      const char* source;  // a fire's model, or a plain light's classname
      const char* what;
    };
    // A plain lamp is a bulb's small source (a sharp shadow); a torch's flame and a large flame
    // are bigger sources (softer, the large flame's the softest).
    const Lamp lamps[] = {{"shadow-lamp", "light", "a lamp, a small light"},
                          {"shadow-torch", "progs/flame.mdl", "a wall torch"},
                          {"shadow-flame", "progs/flame2.mdl", "a large flame, a big light"}};
    const auto floor_under = [&](sh::Vec3f a) {
      return sh::trace_move(l.server->sv, a, {0, 0, 0}, {0, 0, 0}, {a.x, a.y, a.z - 512},
                            sh::kTraceNoMonsters, ps.entity)
          .endpos.z;
    };
    // The views of him standing at `stand`, his back to the light `what` (at `away` degrees
    // round from +x), his own eyes' with how much darker he leaves the floor and where, and
    // the side's; `place` says where he stands for the caption.
    const auto shadow_views = [&](const std::string& id, const std::string& what,
                                  const std::string& place, sh::Vec3f stand, float away) {
      body.origin = stand;
      body.angles = {0, away, 0};
      cl::step_fx(l, shown, fx_state, t + kFxSettle, 0, fx);
      ge::render::FrameView v = base;
      const float eye_map[3] = {body.origin.x, body.origin.y, body.origin.z + 22};
      double eye[3];
      br::to_engine(eye_map, eye);
      for (int c = 0; c < 3; c++) v.eye[c] = eye[c];
      v.heading = ge::core::kPi / 2 - double(away) * ge::core::kPi / 180;
      v.pitch = -0.8;
      // A dozen frames there first: the lights round a new place take their cubes a few a frame
      // (bsp_draw.hpp's fresh_cubes), as they do when a player walks into a room.
      if (device) {
        look.classic = false;
        for (int i = 0; i < settle; ++i)
          cl::draw_world(*device, *frame, v, fx, nullptr, 0, {}, out.view);
      }
      std::string caption = "The player ";
      caption += place;
      caption +=
          ", his back to it, his own eyes looking down at the floor ahead: his body is never drawn "
          "in his own eyes, but it casts his shadow from every light near him whose source "
          "shows (the moving casters' cubes), as soft as the light is big; a fill light hanging "
          "unseen in the air throws none.";
      shoot(id, "THE PLAYER'S SHADOW FROM " + what, caption,
            "his shadow on the floor ahead of him, from his feet outward, sharper near his feet "
            "and softer further off; none in the classic look",
            v);
      if (device) {
        // How much darker the floor ahead is with him than without (the lower half's mean), each
        // drawn a dozen frames first so the resolve holds no trace of the other.
        const auto settled = [&](bool with_him) {
          const bool had = fx.has_self;
          fx.has_self = with_him && had;
          look.classic = false;
          for (int i = 0; i < settle; ++i)
            cl::draw_world(*device, *frame, v, fx, nullptr, 0, {}, out.view);
          fx.has_self = had;
          return ge::gpu::read_now(*device, out);
        };
        const ge::gpu::Image with_img = settled(true);
        const ge::gpu::Image without_img = settled(false);
        const auto luma = [](const ge::gpu::Image& img, size_t i) {
          const uint8_t* q = &img.rgba[i * 4];
          return 0.2126 * q[0] + 0.7152 * q[1] + 0.0722 * q[2];
        };
        double with_him = 0, without = 0;
        const size_t pixels = size_t(with_img.width) * with_img.height;
        for (size_t i = pixels / 2; i < pixels; ++i) {
          with_him += luma(with_img, i);
          without += luma(without_img, i);
        }
        lab.metric(id + "-darker", without > 0 ? 100.0 * (without - with_him) / without : 0, "%",
                   gl::Det::measured);
        // The deepest of it: the 99th percentile of the share each pixel loses with him there
        // (pixels too dark to read left out), what an eye sees as his shadow.
        std::vector<double> lost;
        for (size_t i = 0; i < pixels; ++i)
          if (luma(without_img, i) > 8)
            lost.push_back(std::max(0.0, 1 - luma(with_img, i) / luma(without_img, i)));
        if (!lost.empty()) {
          const auto at99 = lost.begin() + std::ptrdiff_t(lost.size() * 99 / 100);
          std::nth_element(lost.begin(), at99, lost.end());
          lab.metric(id + "-deepest", 100.0 * *at99, "%", gl::Det::measured);
        }
        // Where it falls: the picture with him, greyed and dimmed, and in red how much darker
        // each pixel is with him than without, eight times over.
        gl::Picture shade{int(with_img.width), int(with_img.height), with_img.rgba};
        for (size_t i = 0; i < pixels; ++i) {
          const double grey = luma(with_img, i) * 0.5;
          const double red =
              std::min(255.0, grey + 8 * std::max(0.0, luma(without_img, i) - luma(with_img, i)));
          shade.rgba[i * 4] = uint8_t(red);
          shade.rgba[i * 4 + 1] = uint8_t(grey);
          shade.rgba[i * 4 + 2] = uint8_t(grey);
        }
        lab.shot({id + "-shade",
                  "WHERE HIS SHADOW FALLS: " + what,
                  "The eyes' picture above, greyed, and in red how much darker each pixel is with "
                  "him there than with him gone (eight times over): his shadow from every light "
                  "whose source shows, the casters' cubes' and the capsules'; the light bounced "
                  "round the room never darkened.",
                  "a red shadow on the floor ahead from his feet outward, the strongest where "
                  "the light he stands before falls; nothing red elsewhere",
                  {{"map", map_name}, {"look", "modern"}, {"size", lab.arg("size")}}},
                 shade, gl::Det::measured);
        cl::step_fx(l, shown, fx_state, t + kFxSettle, 0, fx);
      } else {
        // No adapter: the same shot ids, so the digest is the device path's.
        ls::placeholders(lab, {(id + "-shade").c_str()});
      }
      // From the side: his figure (drawn, as another player sees him) and the shadow it throws.
      ge::render::FrameView side = v;
      const double r = double(away) * 3.14159265358979323846 / 180;
      const float cr = float(lm::cos(r)), sr = float(lm::sin(r));
      // Well off to one side, high and a little ahead, looking down across the floor his shadow
      // falls on, his figure at its end: the first of a few places, the widest and highest first,
      // with standing room and clear lines to his chest, his feet and the floor where his shadow
      // falls.
      const float floor_z = body.origin.z - 24;
      const sh::Vec3f chest{body.origin.x, body.origin.y, body.origin.z + 16};
      const sh::Vec3f at_feet{body.origin.x + 8 * cr, body.origin.y + 8 * sr, floor_z + 4};
      const sh::Vec3f floor_ahead{body.origin.x + 56 * cr, body.origin.y + 56 * sr, floor_z + 4};
      sh::Vec3f cam{body.origin.x - 70 * sr + 30 * cr, body.origin.y + 70 * cr + 30 * sr,
                    body.origin.z + 30};
      bool placed_cam = false;
      for (const float aside : {112.0f, 88.0f, 64.0f})
        for (const float up : {104.0f, 80.0f, 56.0f})
          for (const float ahead : {64.0f, 96.0f, 32.0f})
            for (const float hand : {1.0f, -1.0f}) {
              const sh::Vec3f c{body.origin.x + ahead * cr - hand * aside * sr,
                                body.origin.y + ahead * sr + hand * aside * cr, floor_z + up};
              if (!placed_cam && open_line(c, c, 16) && open_line(c, chest, 0) &&
                  open_line(c, at_feet, 0) && open_line(c, floor_ahead, 0)) {
                cam = c;
                placed_cam = true;
              }
            }
      if (!placed_cam) lab.note(id + "-side: no clear place beside him");
      const float side_map[3] = {cam.x, cam.y, cam.z};
      double se[3];
      br::to_engine(side_map, se);
      // Aimed at the floor his shadow falls on, a pace ahead of his feet: it and him both in view.
      double aim[3];
      const float aim_map[3] = {body.origin.x + 32 * cr, body.origin.y + 32 * sr, floor_z + 12};
      br::to_engine(aim_map, aim);
      for (int c = 0; c < 3; c++) side.eye[c] = se[c];
      const double sx = aim[0] - se[0], sy = aim[1] - se[1], sz = aim[2] - se[2];
      side.heading = lm::atan2(sx, sz);
      side.pitch = lm::atan2(sy, std::sqrt(sx * sx + sz * sz));
      cl::Placed figure;
      figure.entity = ps.entity;
      figure.modelindex = body.modelindex;
      figure.origin = body.origin;
      figure.angles = body.angles;
      fx.models.push_back(figure);  // seen from the side, as another player sees him
      fx.has_self = false;          // the figure drawn is the one casting
      shoot(id + "-side", "THE PLAYER'S SHADOW FROM " + what + ", FROM THE SIDE",
            "As above, from ahead of him and to one side, looking back: the shadow his figure "
            "throws on the floor before him, the light behind him.",
            "the figure's shadow on the floor in front of him, the light behind him", side);
      // The same from the side with him and with him gone, side by side (modern, each settled
      // through the resolve): the floor his shadow darkens against the same floor without it.
      if (device) {
        const auto side_settled = [&] {
          look.classic = false;
          for (int i = 0; i < settle; ++i)
            cl::draw_world(*device, *frame, side, fx, nullptr, 0, {}, out.view);
          return ge::gpu::read_now(*device, out);
        };
        const ge::gpu::Image with_img = side_settled();
        fx.models.pop_back();
        const ge::gpu::Image without_img = side_settled();
        fx.models.push_back(figure);
        const int pw = int(with_img.width), ph = int(with_img.height), gap = 4;
        gl::Picture pair{2 * pw + gap, ph,
                         std::vector<uint8_t>(size_t(2 * pw + gap) * size_t(ph) * 4, 255)};
        for (int y = 0; y < ph; ++y)
          for (int x = 0; x < pw; ++x)
            for (int c = 0; c < 4; ++c) {
              const size_t from = (size_t(y) * size_t(pw) + size_t(x)) * 4 + size_t(c);
              pair.rgba[(size_t(y) * size_t(pair.width) + size_t(x)) * 4 + size_t(c)] =
                  with_img.rgba[from];
              pair.rgba[(size_t(y) * size_t(pair.width) + size_t(x + pw + gap)) * 4 + size_t(c)] =
                  without_img.rgba[from];
            }
        lab.shot({id + "-side-pair",
                  "HIS SHADOW FROM " + what + ": WITH HIM, AND WITH HIM GONE",
                  "The side view above (modern), left with him standing there, right with him "
                  "gone: the same floor, lit the same, but for the shadow he throws.",
                  "on the left a darker patch on the floor ahead of his feet, away from the light; "
                  "on the right the same floor evenly lit",
                  {{"map", map_name}, {"look", "modern"}, {"size", lab.arg("size")}}},
                 pair, gl::Det::measured);
      } else {
        ls::placeholders(lab, {(id + "-side-pair").c_str()});
      }
      fx.models.pop_back();
    };
    for (const Lamp& lamp : lamps) {
      // The light's places: the fires the server placed, or the map's plain lights, those whose
      // source shows first, then the brightest.
      std::vector<std::pair<float, sh::Vec3f>> at;
      for (const cl::Placed& p : placed)
        if (l.server->models[size_t(p.modelindex)] == lamp.source) at.push_back({0.0f, p.origin});
      for (const br::Entity& e : world.entities) {
        if (e.get("classname") != lamp.source) continue;
        float o[3];
        if (std::sscanf(e.get("origin").c_str(), "%f %f %f", &o[0], &o[1], &o[2]) != 3) continue;
        float bright = e.get("light").empty() ? 300 : std::strtof(e.get("light").c_str(), nullptr);
        // A lamp whose source shows first (draw_data.hpp's PointLight::seen): a fill light hanging
        // unseen in the air throws no figure's shadow (bsp_draw.hpp's fill_shadows).
        if (frame) {
          const float om[3] = {o[0], o[1], o[2]};
          double oe[3];
          br::to_engine(om, oe);
          for (const ba::PointLight& pl : cl::world_lights(*frame)) {
            const double dx = pl.pos[0] - oe[0], dy = pl.pos[1] - oe[1], dz = pl.pos[2] - oe[2];
            if (pl.seen && dx * dx + dy * dy + dz * dz < 1e-6) bright += 1e6f;
          }
        }
        at.push_back({-bright, {o[0], o[1], o[2]}});
      }
      std::stable_sort(at.begin(), at.end(),
                       [](const auto& a, const auto& b) { return a.first < b.first; });
      // A place to stand one to three metres off a light (the further, the longer his shadow
      // ahead), his back to it: standing room on a floor not far under the light, the light's front
      // (12 units out toward him: a torch's origin is in its wall) in clear sight of his chest, and
      // the most open, level floor ahead of him, where his shadow falls and his eyes look.
      const sh::Vec3f* fire = nullptr;
      sh::Vec3f stand{};
      float away = 0;
      float best = 0;
      for (size_t i = 0; i < at.size() && i < 24 && best < 1; i++) {
        const sh::Vec3f& o = at[i].second;
        for (int k = 0; k < 16; k++)
          for (const float dist : {112.0f, 88.0f, 64.0f, 48.0f}) {
            const double a = k * 0.392699081698724;
            const float cx = float(lm::cos(a)), cy = float(lm::sin(a));
            const sh::Vec3f e{o.x + dist * cx, o.y + dist * cy, o.z};
            if (!open_line(e, e, 16) || !open_line(e, {o.x + 12 * cx, o.y + 12 * cy, o.z}, 0))
              continue;
            const float floor = floor_under(e);
            if (o.z - floor > 160) continue;  // the light far over his head
            const sh::Vec3f origin{e.x, e.y, floor + 24};
            const sh::Vec3f chest{e.x, e.y, floor + 40};
            if (!open_line(origin, origin, 16) || !open_line(chest, e, 0)) continue;
            // The floor ahead: open at his eyes for up to 4 m and level where his shadow falls.
            const sh::Vec3f eye{e.x, e.y, floor + 46};
            const sh::HullTrace ahead = sh::trace_move(l.server->sv, eye, {0, 0, 0}, {0, 0, 0},
                                                       {eye.x + 160 * cx, eye.y + 160 * cy, eye.z},
                                                       sh::kTraceNoMonsters, ps.entity);
            float score = ahead.startsolid ? 0 : ahead.fraction;
            for (const float reach : {32.0f, 72.0f})
              if (std::abs(floor_under({eye.x + reach * cx, eye.y + reach * cy, eye.z}) - floor) >
                  8)
                score *= 0.25f;
            if (score > best) {
              best = score;
              fire = &o;
              stand = origin;
              away = float(a * 180 / 3.14159265358979323846);
            }
          }
      }
      if (fire == nullptr) {
        lab.note(std::string("no ") + lamp.source + " on " + map_name + " with room round it");
        continue;
      }
      shadow_views(lamp.id, lamp.what, std::string("a pace from ") + lamp.what + " on " + map_name,
                   stand, away);
    }
    // In the sun (shadow-sun): where the map's entities stand, one whose line toward the
    // sun reaches the sky through open leaves, standing room there, his back to the sun, the most
    // open level floor ahead, at noon. A map with no sun up or no such place has no view.
    {
      // At noon, the sun high enough to reach a floor between a map's walls.
      const double was_hour = look.air.hour;
      look.air.hour = 13;
      double sun_e[3] = {0, -1, 0};  // no device, no frame: no sun
      if (frame) cl::world_sun(*frame, base, sun_e);
      const double sun_m[3] = {sun_e[0], sun_e[2], sun_e[1]};  // the map's: z up
      // The sun seen from `from`: a line toward it runs out of the map's open leaves into its sky.
      const auto sky_toward_sun = [&](sh::Vec3f from) {
        const sh::Vec3f to{from.x + float(8192 * sun_m[0]), from.y + float(8192 * sun_m[1]),
                           from.z + float(8192 * sun_m[2])};
        const sh::HullTrace tr = sh::trace_move(l.server->sv, from, {0, 0, 0}, {0, 0, 0}, to,
                                                sh::kTraceNoMonsters, ps.entity);
        if (tr.startsolid) return false;
        for (const float back : {-4.0f, 4.0f}) {
          const float q[3] = {tr.endpos.x + back * float(sun_m[0]),
                              tr.endpos.y + back * float(sun_m[1]),
                              tr.endpos.z + back * float(sun_m[2])};
          if (world.leaves[br::leaf_at(world, q)].contents == -6) return true;  // the sky
        }
        return false;
      };
      sh::Vec3f stand{};
      float best = 0;
      const float away = float(lm::atan2(-sun_m[1], -sun_m[0]) * 180 / 3.14159265358979323846);
      const float cx = float(lm::cos(double(away) * 3.14159265358979323846 / 180));
      const float cy = float(lm::sin(double(away) * 3.14159265358979323846 / 180));
      if (sun_m[2] > 0.1) {
        for (const br::Entity& e : world.entities) {
          float o[3];
          if (std::sscanf(e.get("origin").c_str(), "%f %f %f", &o[0], &o[1], &o[2]) != 3) continue;
          const float floor = floor_under({o[0], o[1], o[2] + 16});
          const sh::Vec3f origin{o[0], o[1], floor + 24};
          const sh::Vec3f eye{origin.x, origin.y, floor + 46};
          if (!open_line(origin, origin, 16) || !sky_toward_sun(eye) ||
              !sky_toward_sun({origin.x, origin.y, floor + 8}) ||
              !sky_toward_sun({origin.x + 32 * cx, origin.y + 32 * cy, floor + 2}) ||
              !sky_toward_sun({origin.x + 64 * cx, origin.y + 64 * cy, floor + 2}))
            continue;  // he, and the floor his shadow falls on, in the sun
          const sh::HullTrace ahead = sh::trace_move(l.server->sv, eye, {0, 0, 0}, {0, 0, 0},
                                                     {eye.x + 160 * cx, eye.y + 160 * cy, eye.z},
                                                     sh::kTraceNoMonsters, ps.entity);
          float score = ahead.startsolid ? 0 : ahead.fraction;
          for (const float reach : {32.0f, 72.0f})
            if (std::abs(floor_under({eye.x + reach * cx, eye.y + reach * cy, eye.z}) - floor) > 8)
              score *= 0.25f;
          if (score > best) {
            best = score;
            stand = origin;
          }
        }
      }
      if (best > 0)
        shadow_views("shadow-sun", "the sun", "in the sun on " + map_name, stand, away);
      else
        lab.note("no place in the sun on " + map_name +
                 " (the sun up: " + (sun_m[2] > 0.1 ? "yes" : "no") + ")");
      look.air.hour = was_hour;
    }
    body.origin = was_at;
    body.angles = was_angles;
    cl::step_fx(l, shown, fx_state, t + kFxSettle, 0, fx);
  }
}

}  // namespace shooters_edge::labs::models_lab
