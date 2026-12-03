// LAB `se-q3-world`: A QUAKE III ARENA MAP DRAWN BY THE WINDOW'S OWN WORLD FRAME
// (client/world_draw.hpp, client/world_materials.hpp), in both looks: the classic picture
// (`r_quality` 0: the map's materials stage by stage, shown in the window's surface) and the
// modern look (the BSP renderer's frame with the flames, fog, mirrors and the map's own sky
// played over it). The world is made the way the window makes it (`create_world_draw` in the
// look in force) and every frame comes out of `draw_world`, so what the lab shows is what a
// player sees.
//
// What it measures: with `--orig` (a folder of the game's own frames and the eyes they were
// taken from, porting/parity/q3-look/shots.sh) each view's classic picture against the game's
// frame, the share of pixels within 4 levels; without, the map's first player starts in both
// looks side by side. For each look: how long the world took to make, what the materials drew
// (runs, the sky's faces, fog passes, a portal's view) and the frame's mean level.
//
// Without `--basedir` it runs on a set built in memory
// (shooters_edge/classic/content/q3_set_fixture.hpp): a map of the sample halls with a scripted
// flame and a mirror, so it runs anywhere.
//
// `--things=1` stages a frame's scene in each view of the classic picture: the map's own items
// where its entities put them, two figures ahead of the eye (one carrying the quad), and a rocket
// in flight between them with the light it casts.
//
// ge:summary Lab: a Quake III map through the window's world frame, classic picture and modern look
// ge:keywords lab se-q3-world q3 v46 world-draw window classic-picture quality-0 modern-look
// ge:keywords pixel-match within-4-levels original-frame material-over own-sky create_world_draw
// ge:keywords things figures items shots staged-scene
// ge:skill render brush classic labs
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <numbers>
#include <string>
#include <utility>
#include <vector>

#include "brush/map.hpp"
#include "camera/pose.hpp"
#include "camera/to_view.hpp"
#include "core/libm/libm.hpp"
#include "gpu/device.hpp"
#include "gpu/target.hpp"
#include "lab/lab.hpp"
#include "lab/labs/liquid_scene.hpp"
#include "lab/raster.hpp"
#include "shooters_edge/app/look.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/content/q3_set_fixture.hpp"
#include "shooters_edge/client/files.hpp"
#include "shooters_edge/client/listen.hpp"
#include "shooters_edge/client/view.hpp"
#include "shooters_edge/client/world_draw.hpp"
#include "shooters_edge/client/world_fx.hpp"
#include "shooters_edge/client/world_materials.hpp"
#include "shooters_edge/labs/gpu_q3_views.hpp"
#include "shooters_edge/q3/client/q3_adapter.hpp"
#include "shooters_edge/q3/client/q3_scene.hpp"
#include "shooters_edge/q3/defs/q3_defs.hpp"
#include "shooters_edge/q3/defs/q3_items.hpp"
#include "ui/draw.hpp"
#include "vfs/zip.hpp"

namespace {

namespace cc = ge::classic::content;
namespace cl = shooters_edge::client;
namespace gl = ge::lab;
namespace ls = ge::lab::liquid_scene;
namespace lm = ge::classic::labs;
using gl::Det;

// A map's eye (map units, degrees, pitch down) as the world's frame takes it: a camera's pose
// through the camera's own seam, at the frame's own near plane.
ge::render::FrameView frame_view(const ge::brush::app::MaterialView& eye, double seconds) {
  const auto radians = [](float degrees) { return double(degrees) * (std::numbers::pi / 180.0); };
  ge::render::FrameView view;
  view.time_s = seconds;
  ge::camera::Pose pose;
  pose.near_m = view.near_m;
  pose.eye = cl::engine_point({eye.eye[0], eye.eye[1], eye.eye[2]});
  pose.yaw = cl::engine_heading(eye.yaw);
  pose.pitch = cl::engine_pitch(eye.pitch);
  pose.roll = radians(eye.roll);
  pose.fov_y = radians(eye.fov_y);
  ge::camera::to_frame_view(pose, view);
  return view;
}

// A FRAME'S SCENE STAGED FOR A VIEW: every item of the map where its entity lies, a figure 150
// units ahead of the eye facing it with the rocket launcher, one to its left carrying the quad
// and firing the machine gun, and a rocket flying across between them and the eye. The three
// are entities `first` and the two after: a view's own, so no figure is taken for one that
// stood in the view before.
cl::Q3Scene staged(const ge::brush::Map& map, const lm::View& v, int32_t time_ms, int32_t first) {
  namespace gc = ge::classic;
  cl::Q3Scene scene;
  scene.time_ms = time_ms;
  int32_t entity = 64;
  for (const ge::brush::Entity& e : map.entities) {
    const int32_t row = gc::q3_find_item(e.get("classname"));
    float at[3] = {0, 0, 0};
    if (row == 0 || std::sscanf(e.get("origin").c_str(), "%f %f %f", &at[0], &at[1], &at[2]) != 3)
      continue;
    cl::Q3SceneItem item;
    item.entity = entity++;
    item.item = row;
    item.origin = {at[0], at[1], at[2]};
    scene.items.push_back(item);
  }
  const float yaw = v.eye.yaw * (std::numbers::pi_v<float> / 180.0f);
  const float ahead[2] = {float(ge::core::libm::cos(double(yaw))),
                          float(ge::core::libm::sin(double(yaw)))},
              left[2] = {-ahead[1], ahead[0]};
  const auto stood = [&](float out, float aside) {
    return ge::shooter::Vec3f{v.origin[0] + ahead[0] * out + left[0] * aside,
                              v.origin[1] + ahead[1] * out + left[1] * aside, v.origin[2]};
  };
  cl::Q3SceneFigure one;
  one.entity = first;
  one.client = 0;
  one.origin = stood(150, -30);
  one.pose.view = {0, v.eye.yaw + 180, 0};
  one.pose.now_ms = time_ms;
  one.weapon = gc::kQ3RocketLauncher;
  scene.figures.push_back(one);
  cl::Q3SceneFigure two = one;
  two.entity = first + 1;
  two.client = 1;
  two.origin = stood(190, 60);
  two.pose.view = {0, v.eye.yaw + 150, 0};
  two.weapon = gc::kQ3Machinegun;
  two.powers = 1 << gc::kQ3PowerQuad;
  two.firing = true;
  scene.figures.push_back(two);
  cl::Q3SceneShot rocket;
  rocket.entity = first + 2;
  rocket.weapon = gc::kQ3RocketLauncher;
  rocket.owner = first;
  rocket.origin = stood(90, 20);
  rocket.origin[2] += 12;
  rocket.velocity = {left[0] * 900, left[1] * 900, 0};
  rocket.angles = {0, v.eye.yaw + 90, 0};
  scene.shots.push_back(rocket);
  return scene;
}

struct LookRun {
  const char* id;     // the shot's suffix and the metrics' prefix
  const char* word;   // r_look's
  const char* title;  // in a caption
};
constexpr LookRun kLooks[2] = {{"classic", "classic", "THE CLASSIC PICTURE (QUALITY 0)"},
                               {"modern", "modern", "THE MODERN LOOK"}};

void run(gl::Lab& lab) {
  const std::string basedir = lab.arg("basedir");
  const std::string orig = lab.arg("orig");
  const std::string looks = lab.arg("look");
  std::string map_name = lab.arg("map");
  const auto w = uint32_t(lab.arg_num("width")), h = uint32_t(lab.arg_num("height"));
  const cc::Profile* content = cc::find_profile("q3");
  cl::SearchPath files;
  std::string error;
  bool mounted = content != nullptr;
  if (mounted && basedir.empty()) {
    const auto set = cc::q3_set_fixture(error);
    mounted =
        !set.empty() && cc::add_archive(files, "pak0.pk3", ge::vfs::write_stored_zip(set), error);
    map_name = cc::kFixtureMap;
  } else if (mounted) {
    mounted = cc::open_game_dir(basedir, std::string(content->base_dir), files, error, *content);
  }
  if (!mounted) {
    lab.fail("se-q3-world: the files did not mount: " + error,
             "next: point --basedir at the folder that holds the game's own folder of packs");
    return;
  }

  std::vector<lm::View> views;
  if (!orig.empty()) {
    views = lm::views_of(lab, orig, map_name);
    if (views.empty()) {
      lab.fail("se-q3-world: " + orig + " holds no view" +
                   (map_name.empty() ? std::string() : " of " + map_name),
               "next: write them with porting/parity/q3-look/shots.sh, or drop --map");
      return;
    }
    map_name = views.front().map;  // one map a run
    std::erase_if(views, [&](const lm::View& v) { return v.map != map_name; });
  }
  if (map_name.empty()) {
    lab.fail("se-q3-world: no map named", "next: pass --map=<name> (q3dm1), or --orig=<folder>");
    return;
  }
  const std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, map_name, error);
  if (!map) {
    lab.fail("se-q3-world: " + error, "next: name a map the install holds (--map=q3dm1)");
    return;
  }
  if (map->bsp.map.family != ge::brush::Family::v46) {
    lab.fail("se-q3-world: " + map_name + " is not a Quake III Arena map",
             "next: name one of the game's own maps (--map=q3dm1)");
    return;
  }
  if (views.empty()) views = lm::starts_of(map->bsp.map, map_name, int(lab.arg_num("views")));
  const double seconds = lab.arg_num("time");
  const bool things = lab.arg_num("things") != 0;
  // The figures the staged scene shows, as a match names them: the second wears the first's
  // look when the files hold none of its own.
  const std::vector<std::string> figures = {"sarge/default", "visor/default"};
  const std::vector<std::string> figure_names = {"sarge", "visor"}, figure_skins = {"", ""};

  std::vector<const LookRun*> runs;
  for (const LookRun& l : kLooks)
    if (looks == "both" || looks == l.word) runs.push_back(&l);
  if (runs.empty()) {
    lab.fail("se-q3-world: --look=" + looks + " names no look",
             "next: pass --look=classic, --look=modern or --look=both");
    return;
  }

  auto device = ge::gpu::create_device({.label = "se-q3-world", .validation = 1});
  if (!device) {
    if (ls::gpu_required())
      lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
               "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
    lab.note("No GPU adapter on this machine: no pictures.");
    // The same shots in the same order as the device draws them: the digest hashes their ids.
    for (const LookRun* l : runs)
      for (const lm::View& v : views) {
        const std::string id = v.id + "-" + l->id;
        ls::placeholders(lab, {id.c_str()});
      }
    ls::checked(lab, 0, 0);
    return;
  }
  ge::gpu::Device& d = *device;
  ge::gpu::Target out = ge::gpu::create_target(d, "se-q3-world.final", w, h);

  gl::LabTable scores{"Each view's classic picture against the game's own frame",
                      {"view", "within 4 levels, %", "within 16 levels, %", "mean difference"},
                      {}};
  double worst = 100;
  for (const LookRun* l : runs) {
    const std::string pre = std::string(l->id) + ".";
    shooters_edge::look::Picture picture;
    picture.look = l->word;
    const auto began = std::chrono::steady_clock::now();
    cl::ModelLoad models;
    if (things) models.figures = figures;
    cl::WorldDrawPtr world =
        cl::create_world_draw(d, files, *map, w, h, wgpu::TextureFormat::RGBA8Unorm, picture, {},
                              error, models, cl::q3_adapter());
    if (!world) {
      std::string what = "se-q3-world: no world of ";
      what.append(map_name).append(" in the ").append(l->word).append(" look: ").append(error);
      lab.fail(what,
               "Read the gpu: lines above (games/shooters_edge/client/world_materials.cpp). "
               "Skill: render.");
      return;
    }
    lab.metric(pre + "world-made",
               std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count(), "s",
               Det::measured);
    double level = 0;
    int drawn = 0;
    for (const lm::View& v : views) {
      const std::string id = v.id + "-" + l->id;
      if (!lab.wants(id)) continue;
      const double at_s = seconds > 0 ? seconds : v.eye.seconds;
      const ge::render::FrameView view = frame_view(v.eye, at_s);
      const cl::Q3Scene scene =
          staged(map->bsp.map, v, int32_t(at_s * 1000), 1 + 3 * int32_t(&v - views.data()));
      cl::FxFrame fx;
      if (things) {
        fx.q3 = &scene;
        fx.q3_figures = figure_names;
        fx.q3_skins = figure_skins;
      }
      ge::ui::DrawList overlay;
      overlay.begin(int(w), int(h));
      // Twice: the modern frame's history (its exposure, its temporal filter) settles on the eye.
      for (int pass = 0; pass < (l == &kLooks[0] ? 1 : 2); ++pass)
        cl::draw_world(d, *world, view, fx, nullptr, 1.0 / 60, overlay, out.view);
      ge::gpu::Image img = ge::gpu::read_now(d, out);
      const gl::Picture ours{int(img.width), int(img.height), std::move(img.rgba)};
      level += lm::brightness(ours);
      ++drawn;
      const std::vector<std::pair<std::string, std::string>> inputs = {
          {"map", v.map},
          {"look", l->word},
          {"eye", ls::fixed(v.eye.eye[0], 1) + " " + ls::fixed(v.eye.eye[1], 1) + " " +
                      ls::fixed(v.eye.eye[2], 1)},
          {"angles", ls::fixed(v.eye.pitch, 1) + " " + ls::fixed(v.eye.yaw, 1)}};
      const bool scored =
          l == &kLooks[0] && v.original.width == ours.width && v.original.height == ours.height;
      if (!scored) {
        lab.shot({id, v.id + ": " + l->title,
                  "The window's own frame of the map from this eye, in this look.",
                  l == &kLooks[0]
                      ? "the map as the game's own renderer drew it: its light, its flames and "
                        "glows, its sky"
                      : "the same room under the engine's light, with its flames, glows, fog "
                        "and sky still there",
                  inputs},
                 ours, Det::measured);
        continue;
      }
      double within4 = 0, within16 = 0, mean = 0;
      const gl::Picture apart = lm::parted(v.original, ours, &within4, &within16, &mean);
      worst = std::min(worst, within4);
      scores.rows.push_back(
          {v.id, ls::fixed(within4, 2), ls::fixed(within16, 2), ls::fixed(mean, 2)});
      lab.metric(v.id + ".within-4", within4, "%", Det::measured);
      gl::Picture sheet = gl::create_picture(ours.width * 3 + 40, ours.height + 30, {24, 26, 30});
      gl::draw_text(sheet, 10, 8, "THE GAME'S OWN FRAME", {236, 236, 236});
      gl::draw_text(sheet, 20 + ours.width, 8, "THE WINDOW'S", {236, 236, 236});
      gl::draw_text(sheet, 30 + ours.width * 2, 8,
                    "APART: BLACK WITHIN 4, AMBER WITHIN 16, RED BEYOND", {236, 236, 236});
      ls::paste(sheet, v.original, 10, 22);
      ls::paste(sheet, ours, 20 + ours.width, 22);
      ls::paste(sheet, apart, 30 + ours.width * 2, 22);
      lab.shot({id, v.id + ": " + ls::fixed(within4, 1) + "% WITHIN 4 LEVELS",
                "Left the game's own frame from this eye, middle the window's at quality 0, "
                "right where they part.",
                "The right pane black: every pixel within 4 levels of the game's.", inputs},
               sheet, Det::measured);
    }
    const cl::MaterialsStats stats = cl::world_materials_stats(*world);
    lab.metric(pre + "runs", stats.runs, "count", Det::measured);
    lab.metric(pre + "sky-faces", stats.sky_faces, "count", Det::measured);
    lab.metric(pre + "fog-passes", stats.fog_passes, "count", Det::measured);
    lab.metric(pre + "textures-played", stats.played, "count", Det::measured);
    lab.metric(pre + "own-sky", stats.own_sky ? 1 : 0, "0 or 1", Det::measured);
    lab.metric(pre + "own-sun", stats.own_sun ? 1 : 0, "0 or 1", Det::measured);
    lab.metric(pre + "portal", stats.portal ? 1 : 0, "0 or 1", Det::measured);
    lab.metric(pre + "looked-through", stats.looked_through ? 1 : 0, "0 or 1", Det::measured);
    if (things) {
      lab.metric(pre + "things", stats.things, "meshes", Det::measured);
      lab.metric(pre + "things-lights", stats.things_lights, "count", Det::measured);
      lab.metric(pre + "stood-in", cl::world_wants_figures(*world) ? 1 : 0, "0 or 1",
                 Det::measured);
    }
    if (drawn != 0) lab.metric(pre + "mean-level", level / drawn, "0..255", Det::measured);
    if (drawn != 0 && level / drawn < 2)
      lab.fail("se-q3-world: the " + std::string(l->word) + " look of " + map_name +
                   " is black (mean level " + ls::fixed(level / drawn, 2) + ")",
               "Check that the world took the 46 branch (client/world_materials.cpp's "
               "read_materials) and what materials_stats counts. Skill: render.");
  }
  if (!scores.rows.empty()) {
    lab.table(scores, Det::measured);
    lab.metric("worst.within-4", worst, "%", Det::measured);
    const double hold = lab.arg_num("hold");
    if (worst < hold)
      lab.fail("se-q3-world: a view of " + map_name + " holds " + ls::fixed(worst, 2) +
                   "% of its pixels within 4 levels of the game's frame, under " +
                   ls::fixed(hold, 0) + "%",
               "Open that view's sheet: the right pane shows where it parts. The same view in "
               "the q3-look lab tells the renderer's share from the window's. Skill: classic.");
  }
  ls::checked(lab, int(d.errors.load()), 0);
}

const gl::LabSpec kSpec{
    "se-q3-world",
    gl::LabKind::picture,
    "game:shooters_edge",
    "games/shooters_edge/client/world_materials.hpp",
    "render",
    "Does the window's own world frame draw a Quake III Arena map as the game drew it at quality "
    "0, and keep its flames, fog, mirrors and sky in the modern look?",
    {{"basedir", "", "the install: the folder holding the game's packs (none: a set built here)"},
     {"map", "", "the map drawn (q3dm1); with --orig, only that map's views"},
     {"orig", "", "a folder of the game's own frames: <name>.png and <name>.json a view"},
     {"views", "2", "without --orig: how many of the map's player starts are drawn from"},
     {"look", "both", "classic, modern or both"},
     {"time", "0", "the clock the materials are played at, s (0: each view's own)"},
     {"things", "0", "1: a staged scene in each view (the map's items, two figures, a rocket)"},
     {"hold", "0", "fail when a scored view is under this share within 4 levels, %"},
     {"width", "640", "the frame's width, px"},
     {"height", "480", "the frame's height, px"}},
    "--width=160 --height=120 --views=1 --things=1",
    run};
GE_LAB(kSpec);

}  // namespace
