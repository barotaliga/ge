// A PLAYER'S WARP FILMED for the labs: a figure blown in as ash or crumbling into it (client/
// world_fx.hpp's player dust, app/effects.hpp's dust_in and dust_off, the morph pass's warp) drawn
// as the window draws it, a thirtieth of a second a frame, a picture at each moment asked; or the
// original (r_warps off: the teleport's classic specks, the figure there or gone at once). Seen
// from aside (another player arriving or leaving) or from his own eyes (`first_person`: his own
// arrival: the view's edges touched for a moment at r_arrival, the weapon whole, no ash).
//
// ge:summary Labs' helper: a player's warp in or out filmed through the window's world draw
// ge:keywords lab warp film dust ash spawn teleport first-person held-warp film_warp warp_dust
// ge:keywords arrival-film r_arrival
// ge:skill shooter labs
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "gpu/target.hpp"
#include "lab/gif.hpp"
#include "lab/lab.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/view/view.hpp"
#include "shooters_edge/client/view/warps.hpp"
#include "shooters_edge/client/world/world_draw.hpp"

namespace shooters_edge::labs {

struct WarpFilm {
  std::vector<ge::lab::Picture> pics;
  std::vector<std::string> names;
  std::vector<ge::lab::Picture> frames;  // every frame drawn, at `WarpTake::film_width` (0: none)
};

struct WarpTake {
  client::Placed figure;  // who warps, where and how turned (map units, degrees)
  bool arriving = true;
  bool first_person = false;  // his own arrival through his eyes: the figure is not drawn
  bool enhanced = true;       // the dust (r_warps); false: the original, fog and the figure at once
  effects::Palette palette;  // the pack's (gfx/palette.lmp) for the original's specks; empty: greys
  std::vector<double> moments;  // s into the warp, rising
  uint32_t seed = 1;
  // By a teleporter (`arriving`): out of the water beside him where the map has it, else built up
  // at a dry way out.
  bool teleport = false;
  int film_width = 0;  // above 0: every frame also kept in WarpFilm::frames, shrunk to this width
};

// `take` drawn over `base` (the frame's other models and effects) from `view`, with `hand` in
// hand (null: none), into `film`.
inline void film_warp(ge::gpu::Device& d, client::WorldDraw& world, const ge::gpu::Target& out,
                      const ge::render::FrameView& view, const client::FxFrame& base,
                      const view::HandFrame* hand, const WarpTake& take, WarpFilm& film) {
  namespace fx = shooters_edge::effects;
  client::Warp warp{take.figure.entity, take.figure.origin, 0, take.arriving};
  client::PortalCrossing out_of;
  if (take.teleport && take.arriving) {
    const ge::glass::Plan* water = client::world_models(world).portals;
    const ge::camera::Vec3 at = client::engine_point(take.figure.origin);
    const double p[3] = {at.x, at.y, at.z};
    const double yaw = double(take.figure.angles.y) * 3.14159265358979323846 / 180;
    const bool wet = water != nullptr && client::came_through(*water, p, yaw, out_of);
    warp.way = wet ? client::WarpWay::water : client::WarpWay::built;
  }
  fx::Dust dust = client::player_dust(take.figure.origin, take.figure.angles, take.figure.entity);
  std::vector<float> skin;
  if (client::body_triangles(client::world_models(world), take.figure, view.time_s, skin))
    dust.skin = skin;
  if (take.first_person) {
    dust.keep_off_eye = true;
    for (int k = 0; k < 3; ++k) dust.eye[k] = view.eye[k];
  }
  client::FxFrame f = base;
  f.births.clear();
  std::erase_if(f.models, [&](const client::Placed& m) { return m.entity == take.figure.entity; });
  constexpr double kFrame = 1.0 / 30;
  // Each frame's stage at `age` s: the figure at its share, the weapon's, this frame's ash.
  const auto stage = [&](double age, double was, bool births) {
    client::FxFrame s = f;
    if (!take.enhanced) {
      // The original: the fog at his feet once, the figure there (arriving) or gone (leaving).
      if (take.arriving && !take.first_person) s.models.push_back(take.figure);
      if (births && was < 0) {
        const ge::camera::Vec3 o = client::engine_point(take.figure.origin);
        const double p[3] = {o.x, o.y, o.z};
        fx::teleport_splash(p, take.seed, take.palette, &s.births);
      }
      return s;
    }
    const double shown = client::warp_shown(warp, age);
    if (!take.first_person) {
      client::Placed m = take.figure;
      m.warp = dust.warp;
      m.warp.shown = float(shown);
      if (warp.way == client::WarpWay::built) {
        m.warp = client::built_warp(age, dust, 1);
        client::building_light(age, m, s);
      }
      s.models.push_back(m);
    } else {
      // His weapon stays whole and no ash is thrown at his eyes (world_fx.hpp): the view's edges
      // alone are touched (the post pass's arrival, at r_arrival).
      s.arrival_s = age < client::kArriveS ? age : -1;
      if (warp.way == client::WarpWay::built) s.held_built_s = age;
      if (take.palette.size() >= 768) {
        const double hi =
            std::max({take.palette[42], take.palette[43], take.palette[44], uint8_t{1}});
        for (int k = 0; k < 3; ++k) s.arrival_tint[k] = take.palette[42 + size_t(k)] / hi;
      }
    }
    if (births && was < 0 && warp.way == client::WarpWay::water)
      s.portals.crossings.push_back(out_of);
    if (births && !take.first_person && warp.way == client::WarpWay::spawned)
      client::warp_dust(warp, dust, was, age, take.seed + uint32_t(age * 1000), &s.births);
    return s;
  };
  double age = -1;  // before the first frame
  for (const double moment : take.moments) {
    while (age < moment - 1e-9) {
      const double was = age;
      const int step = age < 0 ? 0 : int((age + 1e-9) / kFrame) + 1;
      age = std::min(moment, step * kFrame);
      ge::render::FrameView fv = view;
      fv.time_s += age;
      const client::FxFrame s = stage(age, was, true);
      client::draw_world(d, world, fv, s, hand, was < 0 ? 0 : age - was, {}, out.view);
      if (take.film_width > 0) {
        const ge::gpu::Image fi = ge::gpu::read_now(d, out);
        film.frames.push_back(ge::lab::shrink(
            ge::lab::Picture{static_cast<int>(fi.width), static_cast<int>(fi.height), fi.rgba},
            take.film_width));
      }
    }
    // The moment held a frame (the particles' step 0), so the picture is the moment's.
    ge::render::FrameView fv = view;
    fv.time_s += age;
    client::draw_world(d, world, fv, stage(age, age, false), hand, 0, {}, out.view);
    const ge::gpu::Image img = ge::gpu::read_now(d, out);
    film.pics.push_back(
        ge::lab::Picture{static_cast<int>(img.width), static_cast<int>(img.height), img.rgba});
    film.names.push_back(std::string(take.arriving ? "ARRIVING " : "LEAVING ") +
                         std::to_string(std::lround(moment * 1000)) + " MS");
  }
  // Every flake out before the next take: three seconds flown with nothing new.
  client::FxFrame quiet = f;
  for (int i = 0; i < 30; i++) client::draw_world(d, world, view, quiet, hand, 0.1, {}, out.view);
}

}  // namespace shooters_edge::labs
