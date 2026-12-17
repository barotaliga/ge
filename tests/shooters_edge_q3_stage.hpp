// THE FIXTURE SET READ AS THE WORLD'S READ HANDS IT TO A GAME'S THINGS, for the tests of Quake
// III's drawers in the classic picture: the small set's map, materials and scene, the things made
// from them, and a frame of a scene asked of them.
//
// ge:summary The test stage for Quake III's things: the fixture set read, the things, a frame
// ge:keywords test q3 q3-things stage fixture things-read things-frame
// ge:skill render shooter testing
#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "assets/image.hpp"
#include "brush/app/material_scene.hpp"
#include "brush/map.hpp"
#include "brush/read.hpp"
#include "brush/write.hpp"
#include "shooters_edge/classic/app/look.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/materials.hpp"
#include "shooters_edge/classic/content/open.hpp"
#include "shooters_edge/client/world_fx.hpp"
#include "shooters_edge/client/world_things.hpp"
#include "shooters_edge/q3/client/q3_scene.hpp"
#include "shooters_edge/q3/client/q3_things.hpp"
#include "shooters_edge/q3/defs/q3_set_fixture.hpp"
#include "vfs/zip.hpp"

namespace q3_stage {

namespace cc = ge::classic::content;
namespace ba = ge::brush::app;
namespace br = ge::brush;
namespace sc = shooters_edge::client;

struct Stage {
  cc::SearchPath files;
  br::Map map;
  // The set's map is drawn but holds no solids. `walled`: the frames are of the hall as brushes
  // instead (`hall`: its floor, and its south wall at y 0 facing north), so a line is cut by it.
  bool walled = false;
  br::Map hall;
  cc::MaterialSet set;
  ba::MaterialLook look;
  ba::MaterialScene scene;
  ba::PictureSource source;
  std::vector<std::string> figures{"sarge/default"};
  std::vector<std::string> names{"sarge"}, skins{""};
  // The models the match numbers: a brush model's entry, one that is a file, one that is not.
  std::vector<std::string> models{"", "*1", "models/powerups/instant/quad_ring.md3",
                                  "models/mapobjects/none.md3"};
  std::unique_ptr<sc::WorldThings> things;
  sc::FxFrame fx;
  ba::MaterialView eye;
  // The materials' clock: the scene's own unless `own_clock`, when `eye.seconds` is kept as set
  // (a game joined draws on the window's clock, not the game's).
  bool own_clock = false;
  // The player's settings a frame is drawn with: the game's own rockets, blasts, hits, blood,
  // spent cases, muzzle flash, teleport flash, wall marks, returning items, bubbles and flares (the
  // shared ones off, which draw theirs in the window's effects instead).
  ge::classic::look::Picture picture = [] {
    ge::classic::look::Picture p;
    p.ce.trails = p.ce.explosions = p.ce.hits = p.ce.blood = p.ce.shells = p.ce.muzzles =
        p.ce.warps = p.ce.decals = p.ce.respawns = p.ce.beams = p.ce.bubbles = p.ce.flares = false;
    p.ragdoll_gibs = false;  // the game's own gibs; v_ragdoll_gibs's throw is tested on its own
    return p;
  }();

  bool open() {
    std::string error;
    std::vector<uint8_t> map_file;
    auto set_files = cc::q3_set_fixture(error);
    for (const auto& f : set_files)
      if (f.first == std::string("maps/") + cc::kFixtureMap + ".bsp") map_file = f.second;
    if (map_file.empty() ||
        !cc::add_archive(files, "pak0.pk3", ge::vfs::write_stored_zip(set_files), error) ||
        !br::read_bsp(map_file, &map, &error)) {
      return false;
    }
    set = cc::open_materials(files);
    source = [this](std::string_view name, ge::assets::Image* out) {
      std::optional<ge::assets::Image> img = cc::open_picture(files, name);
      if (!img) return false;
      *out = std::move(*img);
      return true;
    };
    if (!ba::build_material_scene(map, set.book, source, look, &scene, &error)) return false;
    if (walled && !solid_hall(&hall)) return false;
    things = sc::make_q3_things(read());
    fx.q3_figures = names;
    fx.q3_skins = skins;
    return things != nullptr;
  }

  // What the world's read hands a drawer (after `open`).
  sc::ThingsRead read() {
    sc::ThingsRead r;
    r.files = &files;
    r.scene = &scene;
    r.book = &set.book;
    r.pictures = &source;
    r.map = &map;
    r.figures = figures;
    r.models = models;
    return r;
  }

  // The hall's floor (z 0) and south wall (y 0) as brushes in a 46 map.
  static bool solid_hall(br::Map* out) {
    br::BrushWorld world;
    world.models.resize(1);
    const float floor_lo[3] = {0, -16, -16}, floor_hi[3] = {512, 384, 0};
    const float wall_lo[3] = {0, -16, 0}, wall_hi[3] = {512, 0, 256};
    world.models[0].push_back(br::box_brush(floor_lo, floor_hi));
    world.models[0].push_back(br::box_brush(wall_lo, wall_hi));
    std::vector<uint8_t> bytes;
    std::string error;
    return br::write_brush_world(world, &bytes, &error, br::Family::v46) &&
           br::read_bsp(bytes, out, &error);
  }

  sc::ThingsDrawn frame(const sc::Q3Scene& s) {
    fx.q3 = &s;
    if (!own_clock) eye.seconds = float(s.time_ms) * 0.001f;
    sc::ThingsFrame f;
    f.fx = &fx;
    f.map = walled ? &hall : &map;
    f.look = &look;
    f.eye = &eye;
    f.picture = &picture;
    return things->frame(f);
  }
};

// A figure standing in the hall, `x` along it.
inline sc::Q3SceneFigure standing(int32_t entity, int32_t client, float x) {
  sc::Q3SceneFigure f;
  f.entity = entity;
  f.client = client;
  f.origin = {x, 64, 24};
  return f;
}

}  // namespace q3_stage
