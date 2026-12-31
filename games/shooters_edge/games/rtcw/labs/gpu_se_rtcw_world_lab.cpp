// LAB `se-rtcw-world`: A RETURN TO CASTLE WOLFENSTEIN MAP DRAWN BY THE WINDOW'S OWN WORLD FRAME
// (client/world/world_draw.hpp) through the game's adapter (games/rtcw/client/rtcw_adapter.hpp), in
// both looks: the classic picture (`r_quality` 0) and the modern look. The world is made the way
// the window makes it and every frame comes out of `draw_world`, so what the lab shows is what a
// player sees of the map itself: no entities, no HUD, no held weapon.
//
// What it measures: with `--orig` (a folder of the game's own frames and the eyes they were taken
// from, porting/parity/rtcw-look/shots.sh) each view's classic picture against the game's frame,
// the share of pixels within 4 and 16 levels and the mean difference, the two side by side with
// where they part; without, the map's first player starts in both looks. For each look: how long
// the world took to make, the frame's mean level and, with `--frames`, a frame's time. A map named
// mp_* is read from the multiplayer packs, any other from the campaign's.
//
// It needs the player's own packs (`--content`, the folder holding main/); without them it notes
// so and draws nothing.
//
// ge:summary Lab: a Return to Castle Wolfenstein map through the window's world frame, both looks
// ge:keywords lab se-rtcw-world rtcw v47 world-draw window classic-picture quality-0 modern-look
// ge:keywords pixel-match within-4-levels original-frame escape1 mp_beach
// ge:skill render bsp classic labs
#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#include "console/console.hpp"
#include "core/num_text.hpp"
#include "gpu/device.hpp"
#include "gpu/target.hpp"
#include "lab/lab.hpp"
#include "lab/labs/liquid_scene.hpp"
#include "lab/raster.hpp"
#include "shooters_edge/app/look.hpp"
#include "shooters_edge/classic/content/materials.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/module/client_module.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_view_fog.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_adapter.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_cvars_map.hpp"
#include "shooters_edge/games/rtcw/labs/rtcw_lab_files.hpp"
#include "shooters_edge/labs/gpu_world_views.hpp"
#include "shooters_edge/menu/quality.hpp"
#include "ui/draw.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace gl = ge::lab;
namespace ls = ge::lab::liquid_scene;
namespace lm = ge::classic::labs;
using ge::core::num::to_fixed;
using gl::Det;

// The game's standing eye over the player's origin.
constexpr float kStandingEye = 40;
// A surface the map never draws (its texture's flag).
constexpr uint32_t kNoDraw = 0x80;

struct Look {
  const char* id;
  const char* title;
  bool classic;
};
constexpr Look kLooks[] = {{"classic", "THE CLASSIC PICTURE", true},
                           {"modern", "THE MODERN LOOK", false}};

// The eyes of `spots`: "x y z pitch yaw", a semicolon between two.
std::vector<lm::View> views_at(const std::string& spots, const std::string& map) {
  std::vector<lm::View> out;
  std::istringstream each(spots);
  for (std::string words; std::getline(each, words, ';');) {
    lm::View v;
    v.map = map;
    v.id = map + "-" + std::to_string(out.size() + 1);
    v.eye_height = kStandingEye;
    std::istringstream in(words);
    if (!(in >> v.eye.eye[0] >> v.eye.eye[1] >> v.eye.eye[2] >> v.eye.pitch >> v.eye.yaw))
      return {};
    for (size_t k = 0; k < 3; ++k) v.origin[k] = v.eye.eye[k];
    v.origin[2] -= kStandingEye;
    out.push_back(std::move(v));
  }
  return out;
}

gl::Picture side_by_side(const gl::Picture& a, const char* a_title, const gl::Picture& b,
                         const char* b_title, const gl::Picture* c, const char* c_title) {
  const int n = c != nullptr ? 3 : 2;
  gl::Picture out = gl::create_picture(a.width * n + 10 * (n + 1), a.height + 30, {24, 26, 30});
  const gl::Picture* parts[] = {&a, &b, c};
  const char* titles[] = {a_title, b_title, c_title};
  for (int i = 0; i < n; ++i) {
    const int x = 10 + i * (a.width + 10);
    gl::draw_text(out, x, 8, titles[i], {236, 236, 236});
    gl::blit(out, *parts[i], x, 22);
  }
  return out;
}

void run(gl::Lab& lab) {
  const std::string root = lab.arg("content");
  const std::string orig = lab.arg("orig");
  std::string map_name = lab.arg("map");
  const auto w = uint32_t(lab.arg_num("width")), h = uint32_t(lab.arg_num("height"));
  if (root.empty()) {
    lab.note("se-rtcw-world: no --content, so no map of the game's is drawn");
    return;
  }
  std::vector<lm::View> views;
  if (!orig.empty()) {
    views = lm::views_of(lab, orig, map_name, kStandingEye);
    if (views.empty()) {
      lab.fail("se-rtcw-world: " + orig + " holds no view of " + map_name,
               "next: write them with porting/parity/rtcw-look/shots.sh, or drop --orig");
      return;
    }
  }
  cl::SearchPath files;
  std::string error;
  const bool multiplayer = map_name.rfind("mp_", 0) == 0;
  if (!shooters_edge::labs::rtcw_lab_files(root, multiplayer, files, error)) {
    lab.fail("se-rtcw-world: the packs did not mount: " + error,
             "next: point --content at the folder that holds main/");
    return;
  }
  const std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, map_name, error);
  if (!map) {
    lab.fail("se-rtcw-world: " + error, "next: name a map the packs hold (--map=escape1)");
    return;
  }
  // The fog the map starts in, as its materials name it.
  ge::bsp::app::FrameFog fog;
  // The map's faces' materials as the world reads them: each one the scripts define but refuse is
  // drawn as the stand-in picture, so each is listed with why.
  {
    // Read as the window reads them: the game's own rules for the program the map belongs to,
    // then the adapter's options (its surface words, compressed pictures).
    ge::bsp::MaterialOptions options;
    if (const ge::classic::content::Profile* row = ge::classic::content::find_profile("rtcw"))
      options.rules = ge::classic::content::material_rules_of(*row, multiplayer);
    const cl::GameAdapter& game = cl::rtcw_adapter();
    game.material_options(game, files, map_name, options);
    const ge::classic::content::MaterialSet set =
        ge::classic::content::open_materials(files, options, map_name);
    const cl::RtcwMapFogs fogs = cl::rtcw_map_fogs(map->bsp.map, set.book);
    fog = cl::rtcw_frame_fog(ge::classic::rtcw_map_fog(fogs.air).fog,
                             ge::bsp::app::distance_fog(fogs.sky));
    fog.scene = cl::rtcw_sky_scene(map->bsp.map);
    gl::LabTable refused{
        "The map's materials drawn as the stand-in picture", {"material", "why"}, {}};
    const ge::bsp::MaterialFiles has = ge::classic::content::material_files(files);
    std::set<std::string> seen;
    int missing = 0;
    // Only what a face draws: the brushes' own (clip, caulk, hint) are never drawn.
    std::set<uint32_t> drawn;
    for (const ge::bsp::Surface& face : map->bsp.map.surfaces) drawn.insert(face.texture);
    for (const uint32_t index : drawn) {
      if (index >= map->bsp.map.textures.size()) continue;
      const ge::bsp::Texture& t = map->bsp.map.textures[index];
      if (!seen.insert(ge::bsp::material_key(t.name)).second) continue;
      const ge::bsp::Material* m = set.book.find(t.name);
      if (m != nullptr && m->refused()) {
        refused.rows.push_back({t.name, m->fault});
      } else if (m == nullptr && (t.flags & kNoDraw) == 0 && !has.has_picture(t.name + ".tga")) {
        refused.rows.push_back({t.name, "no definition found and no picture of the name"});
        ++missing;
      }
    }
    lab.metric("materials.scripts", double(set.scripts.size()), "count", Det::measured);
    lab.metric("materials.refused", double(refused.rows.size() - size_t(missing)), "count",
               Det::measured);
    lab.metric("materials.missing", missing, "count", Det::measured);
    if (!refused.rows.empty()) lab.table(refused);
  }
  if (const std::string spots = lab.arg("spots"); views.empty() && !spots.empty()) {
    views = views_at(spots, map_name);
    if (views.empty()) {
      lab.fail("se-rtcw-world: --spots=\"" + spots + "\" names no eye",
               "next: write each as \"x y z pitch yaw\", a semicolon between two");
      return;
    }
  }
  if (views.empty())
    views = lm::starts_of(map->bsp.map, map_name, int(lab.arg_num("views")), kStandingEye);

  auto device = ge::gpu::create_device({.label = "se-rtcw-world", .validation = 1});
  if (!device) {
    if (ls::gpu_required())
      lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
               "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
    lab.note("No GPU adapter on this machine: no pictures.");
    return;
  }
  ge::gpu::Device& d = *device;
  ge::gpu::Target out = ge::gpu::create_target(d, "se-rtcw-world.final", w, h);

  gl::LabTable scores{"Each view's classic picture against the game's own frame",
                      {"view", "within 4 levels, %", "within 16 levels, %", "mean difference"},
                      {}};
  std::vector<gl::Picture> classic_frames(views.size());
  // The game's own frames are of the world alone: no door, lift or grate stands in them. So each
  // brush model is listed as the server lists it, and the frame places none of them.
  const cl::GameScene nothing;
  std::vector<std::string> doors(1);
  if (!orig.empty())
    for (size_t i = 1; i < map->bsp.map.models.size(); ++i)
      doors.push_back("*" + std::to_string(i));
  cl::ModelLoad listed;
  listed.names = doors;
  const std::string looks = lab.arg("looks");
  const int timed = int(lab.arg_num("frames"));
  for (const Look& l : kLooks) {
    if (looks.find(l.id) == std::string::npos) continue;
    const std::string pre = std::string(l.id) + ".";
    shooters_edge::look::Picture picture;
    picture.classic = l.classic;
    ge::console::Console con;
    cl::add_rtcw_map_cvars(con.cvars(), picture.q3fx);  // the game's own light, in both looks
    if (!l.classic) {
      shooters_edge::look::add_picture_cvars(con, picture);
      shooters_edge::menu::add_quality(con);
      con.execute(lab.arg("cvars"));
      con.execute(lab.cvars());
    }
    const auto began = std::chrono::steady_clock::now();
    cl::WorldDrawPtr world =
        cl::create_world_draw(d, files, *map, w, h, wgpu::TextureFormat::RGBA8Unorm, picture, {},
                              error, listed, cl::rtcw_adapter());
    if (!world) {
      std::string what = "se-rtcw-world: no world of ";
      what.append(map_name).append(" in the ").append(l.id).append(" look: ").append(error);
      lab.fail(what,
               "Read the gpu: lines above (games/shooters_edge/client/world/world_materials.cpp). "
               "Skill: render.");
      return;
    }
    lab.metric(pre + "world-made",
               std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count(), "s",
               Det::measured);
    double level = 0;
    std::vector<double> frame_ms;
    for (size_t i = 0; i < views.size(); ++i) {
      const lm::View& v = views[i];
      const ge::render::FrameView view = lm::frame_view(v.eye, v.eye.seconds);
      cl::FxFrame fx;
      if (lab.arg("fog") != "off") fx.distance_fog = &fog;
      if (!orig.empty()) fx.scene = &nothing;
      ge::ui::DrawList overlay;
      overlay.begin(int(w), int(h));
      // Twice: the modern frame's history (its exposure, its temporal filter) settles on the eye.
      for (int pass = 0; pass < (l.classic ? 1 : 2); ++pass)
        cl::draw_world(d, *world, view, fx, nullptr, 1.0 / 60, overlay, out.view);
      ge::gpu::Image img = ge::gpu::read_now(d, out);
      for (int again = 0; again < timed; ++again) {  // the settled frame, read back to its end
        const auto from = std::chrono::steady_clock::now();
        cl::draw_world(d, *world, view, fx, nullptr, 1.0 / 60, overlay, out.view);
        (void)ge::gpu::read_now(d, out);
        frame_ms.push_back(
            std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - from)
                .count());
      }
      gl::Picture ours{int(img.width), int(img.height), std::move(img.rgba)};
      level += lm::brightness(ours);
      if (l.classic) classic_frames[i] = ours;
      lab.shot({v.id + "-" + l.id,
                map_name + ": " + l.title,
                "The map alone from the player's eye at " + to_fixed(v.eye.eye[0], 0) + " " +
                    to_fixed(v.eye.eye[1], 0) + " " + to_fixed(v.eye.eye[2], 0) +
                    ", drawn by the "
                    "window's world frame in " +
                    (l.classic ? "the classic picture" : "the modern look") + ".",
                "the map's walls, light and sky as the game shows them; nothing missing or black",
                {}},
               ours, Det::measured);
    }
    if (!frame_ms.empty()) {
      const auto middle = frame_ms.begin() + std::ptrdiff_t(frame_ms.size() / 2);
      std::nth_element(frame_ms.begin(), middle, frame_ms.end());
      lab.metric(pre + "frame", *middle, "ms", Det::measured);
    }
    lab.metric(pre + "level", views.empty() ? 0 : level / double(views.size()), "0..255",
               Det::measured);
  }
  // Each classic picture against the game's own frame.
  for (size_t i = 0; i < views.size(); ++i) {
    const lm::View& v = views[i];
    if (v.original.width == 0 || classic_frames[i].width != v.original.width ||
        classic_frames[i].height != v.original.height)
      continue;
    double within4 = 0, within16 = 0, mean = 0;
    const gl::Picture apart = lm::parted(classic_frames[i], v.original, &within4, &within16, &mean);
    scores.rows.push_back({v.id, to_fixed(within4, 1), to_fixed(within16, 1), to_fixed(mean, 1)});
    lab.metric(v.id + ".within-4", within4, "%", Det::measured);
    lab.metric(v.id + ".within-16", within16, "%", Det::measured);
    lab.shot({v.id + "-against",
              map_name + ": OURS AGAINST THE GAME'S OWN FRAME",
              "The classic picture beside the original game's frame from the same eye, and where "
              "they part (black within 4 levels, amber within 16, red beyond).",
              "the two alike; red only where the original draws what ours leaves out",
              {}},
             side_by_side(classic_frames[i], "OURS", v.original, "THE GAME'S OWN", &apart,
                          "WHERE THEY PART"),
             Det::measured);
  }
  if (!scores.rows.empty()) lab.table(scores);
}

const gl::LabSpec kSpec{
    "se-rtcw-world",
    gl::LabKind::picture,
    "game:shooters_edge",
    "games/shooters_edge/client/world/world_draw.hpp (the window's world frame) on Return to "
    "Castle "
    "Wolfenstein's maps, games/rtcw/client/rtcw_adapter.hpp",
    "render",
    "Does the window's world frame draw a Return to Castle Wolfenstein map from the player's eye "
    "in both looks, and how close is the classic picture to the game's own frame?",
    {
        {"content", "", "the folder that holds the game's main/; empty: nothing is drawn"},
        {"map", "escape1", "the map drawn (mp_* from the multiplayer packs)"},
        {"orig", "", "a folder of the game's own frames and their eyes (rtcw-look/shots.sh)"},
        {"views", "2", "without --orig: how many of the map's player starts are drawn"},
        {"spots", "", "eyes in the map's units and degrees: \"x y z pitch yaw; ...\""},
        {"fog", "on", "off: the maps drawn in clear air, as the original's r_wolffog 0"},
        {"looks", "classic,modern", "the looks drawn: classic, modern or both"},
        {"width", "640", "the frame's width"},
        {"height", "480", "the frame's height"},
        {"frames", "0", "how many more frames of each view are timed (their median, ms)"},
        {"cvars", "", "console lines for the modern look's picture (\"r_quality 5\")"},
    },
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
