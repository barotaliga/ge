// CLASSIC ENHANCE IN EVERY GAME, CHECKED ON ONE SPOT A GAME: each classic game's map drawn by the
// window's own world frame (`create_world_draw`, `draw_world`) at quality 0, 5 and 10, then at 10
// with each enhanced feature switched off in turn, the picture held against quality 10's. A
// feature that changes nothing on a spot where it should show (the textures, the relief, the
// rebaked light) is a feature the game never reads.
//
//   labs ce-games --games="q1=/games/quake:dm2;q2=/games/quake2:base1;q3=/games/quake3:q3dm1"
//   labs ce-games --games=q3=/games/quake3:q3dm1 --switches=r_textures_upscale,r_relief,r_rebake
//
// - **The games** (`--games`): `<id>=<install>:<map>`, `;` between, an id a content row names
//   (q1, q2, q3); `fixture` draws Quake III Arena's test halls, so the lab runs with no install.
//   The spot is `--views`'s `x,y,z,yaw,pitch` for each game in order, else the map's first start.
// - **The cache**: the enhancer's, found as the window finds it (`GE_CLASSIC_CACHE`); a game with
//   none shows the features that need no cache (the light, the liquids, the sky, the bloom).
// - **The answer**: a table, a row a feature and a column a game, of the mean change (levels) its
//   switch makes; a sheet a game of quality 0, 5 and 10; with `--must`, the lab fails when one of
//   those features changes nothing in a game.
//
// ge:summary Classic enhance in every game: each game's spot at quality 0/5/10, each switch off
// ge:keywords ce-games classic-enhance every-game switches r_quality matrix quality-0 quality-10
// ge:keywords enhanced-textures relief rebake switch-off feature-check m107
// ge:skill enhance labs
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <numbers>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "bsp/map.hpp"
#include "camera/pose.hpp"
#include "camera/to_view.hpp"
#include "console/console.hpp"
#include "gpu/device.hpp"
#include "gpu/target.hpp"
#include "lab/lab.hpp"
#include "lab/labs/liquid_scene.hpp"
#include "lab/raster.hpp"
#include "shooters_edge/app/look.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/classic/enhance_switches.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/listen/listen.hpp"
#include "shooters_edge/client/module/game_adapter.hpp"
#include "shooters_edge/client/view/view.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/menu/quality.hpp"
#include "vfs/zip.hpp"
#if SE_BUILT_Q3
#include "shooters_edge/games/q3/defs/q3_set_fixture.hpp"
#endif

namespace {

namespace cc = ge::classic::content;
namespace cl = shooters_edge::client;
namespace gl = ge::lab;
namespace ls = ge::lab::liquid_scene;
using gl::Det;

// The features a spot of the world shows: the switches the world's frame reads with no scene
// staged in it (a shot, a death, a figure: those the effects' labs answer).
constexpr std::string_view kWorldSwitches =
    "r_textures_upscale,r_relief,r_parallax,r_glow,r_rebake,r_flicker,r_shadows_live,r_ao,r_water,"
    "r_lava,r_slime,r_teleports,r_skies,r_flames,r_bonfires,r_fog,r_clouds,r_wind,r_reflections,"
    "r_bloom";

// One game's spot: its install, map and eye.
struct Spot {
  std::string id;       // the content row's (q1, q2, q3)
  std::string install;  // the folder holding the game's own folder ("" with the fixture)
  std::string map;
  bool fixture = false;
  bool placed = false;  // the eye given (else the map's first start)
  float eye[3] = {0, 0, 0};
  float yaw = 0, pitch = 0;
};

std::vector<std::string> split(const std::string& text, char by) {
  std::vector<std::string> out;
  std::stringstream in(text);
  for (std::string part; std::getline(in, part, by);)
    if (!part.empty()) out.push_back(part);
  return out;
}

// `--games`'s entries: false with the reason on a malformed one.
bool spots_of(const std::string& games, const std::string& views, std::vector<Spot>& out,
              std::string& error) {
  for (const std::string& entry : split(games, ';')) {
    Spot s;
    if (entry == "fixture") {
      s.id = "q3", s.fixture = true;
    } else {
      const size_t eq = entry.find('='), colon = entry.rfind(':');
      if (eq == std::string::npos || colon == std::string::npos || colon < eq) {
        error = "'" + entry + "' is not <id>=<install>:<map>";
        return false;
      }
      s.id = entry.substr(0, eq);
      s.install = entry.substr(eq + 1, colon - eq - 1);
      s.map = entry.substr(colon + 1);
    }
    out.push_back(std::move(s));
  }
  const std::vector<std::string> eyes = split(views, ';');
  for (size_t k = 0; k < eyes.size() && k < out.size(); ++k) {
    Spot& s = out[k];
    s.placed = std::sscanf(eyes[k].c_str(), "%f,%f,%f,%f,%f", &s.eye[0], &s.eye[1], &s.eye[2],
                           &s.yaw, &s.pitch) == 5;
    if (!s.placed) {
      error = "--views entry '" + eyes[k] + "' is not x,y,z,yaw,pitch";
      return false;
    }
  }
  return !out.empty() || (error = "no game named", false);
}

// The map's first player start, the eye a standing player's over it.
void first_start(const ge::bsp::Map& map, Spot& s) {
  for (const char* kind : {"info_player_deathmatch", "info_player_start"})
    for (const ge::bsp::Entity& e : map.entities) {
      if (e.get("classname") != kind) continue;
      std::sscanf(e.get("origin").c_str(), "%f %f %f", &s.eye[0], &s.eye[1], &s.eye[2]);
      s.eye[2] += 24;
      s.yaw = float(std::strtod(e.get("angle").c_str(), nullptr));
      return;
    }
}

ge::render::FrameView frame_view(const Spot& s, double seconds) {
  const auto radians = [](double degrees) { return degrees * (std::numbers::pi / 180.0); };
  ge::render::FrameView view;
  view.time_s = seconds;
  ge::camera::Pose pose;
  pose.near_m = view.near_m;
  pose.eye = cl::engine_point({s.eye[0], s.eye[1], s.eye[2]});
  pose.yaw = cl::engine_heading(s.yaw);
  pose.pitch = cl::engine_pitch(s.pitch);
  pose.fov_y = radians(73.74);  // a 90 degree width at 4:3
  ge::camera::to_frame_view(pose, view);
  return view;
}

// The mean difference of a colour between two pictures of one size, levels.
double apart(const gl::Picture& a, const gl::Picture& b) {
  if (a.rgba.size() != b.rgba.size() || a.rgba.empty()) return 0;
  double sum = 0;
  for (size_t i = 0; i < a.rgba.size(); i += 4)
    for (size_t c = 0; c < 3; ++c) sum += std::abs(int{a.rgba[i + c]} - int{b.rgba[i + c]});
  return sum / (double(a.rgba.size()) * 0.75);  // three colours of every four bytes
}

// The picture's mean level over its three colours, 0..255.
double mean_level(const gl::Picture& p) {
  double sum = 0;
  for (size_t i = 0; i < p.rgba.size(); i += 4) sum += p.rgba[i] + p.rgba[i + 1] + p.rgba[i + 2];
  return p.rgba.empty() ? 0 : sum / (double(p.rgba.size()) * 0.75);
}

// What one drawing of a spot asks: the look, the quality, a switch off.
struct Ask {
  std::string label;  // q0, q5, q10, or the switch's id
  int quality = 10;
  const ge::classic::SwitchSpec* off = nullptr;
};

bool open_files(const Spot& s, cl::SearchPath& files, std::string& error) {
  if (s.fixture) {
#if SE_BUILT_Q3
    const auto set = cc::q3_set_fixture(error);
    return !set.empty() &&
           cc::add_archive(files, "pak0.pk3", ge::vfs::write_stored_zip(set), error);
#else
    error = "this build has no Quake III Arena, whose halls the fixture is";
    return false;
#endif
  }
  const cc::Profile* row = cc::find_profile(s.id);
  if (row == nullptr) {
    error = "no game has the id '" + s.id + "' (q1, q2, q3)";
    return false;
  }
  return cc::open_game_dir(s.install, std::string(row->base_dir), files, error, *row);
}

// A world made for one drawing: its picture (the world reads it every frame, so a switch flipped
// on it shows in the next frame unless the world baked it when it was made) and the world.
struct Made {
  std::unique_ptr<shooters_edge::look::Picture> picture;
  std::unique_ptr<ge::console::Console> con;
  cl::WorldDrawPtr world;
};

// The world of `map` as `ask` says; an empty world with the reason when none was made.
Made make_world(ge::gpu::Device& d, const cl::SearchPath& files, const cl::LoadedMap& map,
                const Spot& s, const Ask& ask, uint32_t w, uint32_t h, std::string& error) {
  Made m;
  m.picture = std::make_unique<shooters_edge::look::Picture>();
  m.con = std::make_unique<ge::console::Console>();
  m.picture->classic = ask.quality == 0;
  // Every quality through the console, 0 too: it sets the look's own settings for the level (the
  // classic light's), which a picture left at its defaults does not have.
  shooters_edge::look::add_picture_cvars(*m.con, *m.picture);
  shooters_edge::menu::add_quality(*m.con);
  m.con->execute("r_quality " + std::to_string(ask.quality));
  if (ask.off != nullptr) m.picture->ce.*(ask.off->field) = false;
  m.world = cl::create_world_draw(d, files, map, w, h, wgpu::TextureFormat::RGBA8Unorm, *m.picture,
                                  {}, error, {}, cl::adapter_of(s.id));
  return m;
}

// The spot drawn by `m`'s world.
gl::Picture draw_spot(ge::gpu::Device& d, ge::gpu::Target& out, Made& m, const Spot& s, bool modern,
                      uint32_t w, uint32_t h) {
  const ge::render::FrameView view = frame_view(s, 1.0);
  cl::FxFrame fx;
  ge::ui::DrawList overlay;
  overlay.begin(int(w), int(h));
  // Twice in the modern look: its exposure and temporal filter settle on the eye.
  for (int pass = 0; pass < (modern ? 2 : 1); ++pass)
    cl::draw_world(d, *m.world, view, fx, nullptr, 1.0 / 60, overlay, out.view);
  ge::gpu::Image img = ge::gpu::read_now(d, out);
  return gl::Picture{int(img.width), int(img.height), std::move(img.rgba)};
}

void run(gl::Lab& lab) {
  std::vector<Spot> spots;
  std::string error;
  if (!spots_of(lab.arg("games"), lab.arg("views"), spots, error)) {
    lab.fail("ce-games: --games: " + error,
             "next: pass --games=\"q1=<install>:dm2;q3=<install>:q3dm1\", or fixture");
    return;
  }
  const auto w = uint32_t(lab.arg_num("width")), h = uint32_t(lab.arg_num("height"));
  std::vector<Ask> asks{{"q0", 0, nullptr}, {"q5", 5, nullptr}, {"q10", 10, nullptr}};
  const std::string wanted =
      lab.arg("switches").empty() ? std::string(kWorldSwitches) : lab.arg("switches");
  for (const std::string& id : split(wanted, ',')) {
    const ge::classic::SwitchSpec* sw = ge::classic::find_switch(id);
    if (sw == nullptr) {
      lab.fail("ce-games: --switches names '" + id + "', which is no classic-enhance switch",
               "next: name one of games/shooters_edge/classic/enhance_switches.cpp's kSwitches");
      return;
    }
    asks.push_back({id, 10, sw});
  }
  const std::vector<std::string> must = split(lab.arg("must"), ',');
  const bool pairs = lab.arg_num("pairs") > 0;

  auto device = ge::gpu::create_device({.label = "ce-games", .validation = 1});
  if (!device) {
    if (ls::gpu_required())
      lab.fail("no GPU device, and GE_GPU_REQUIRE=1",
               "Install Mesa's Vulkan drivers (apt install mesa-vulkan-drivers). Skill: gpu.");
    lab.note("No GPU adapter on this machine: no pictures.");
    for (const Spot& s : spots) {
      const std::string id = s.id + "-qualities";
      ls::placeholders(lab, {id.c_str()});
    }
    ls::checked(lab, 0, 0);
    return;
  }
  ge::gpu::Device& d = *device;
  ge::gpu::Target out = ge::gpu::create_target(d, "ce-games.final", w, h);

  gl::LabTable table{
      "The change each feature's switch makes at quality 10, mean levels", {"feature"}, {}};
  for (const Ask& a : asks)
    if (a.off != nullptr) table.rows.push_back({a.label});
  for (Spot& s : spots) {
#if !SE_BUILT_Q3
    if (s.fixture) {  // the halls are Quake III Arena's: a build without it has nothing to draw
      lab.note(
          "ce-games: this build has no Quake III Arena, whose halls the fixture is: pass "
          "--games for a built game's install");
      continue;
    }
#endif
    cl::SearchPath files;
    if (!open_files(s, files, error)) {
      lab.fail("ce-games: " + s.id + "'s files did not mount: " + error,
               "next: point the entry at the folder that holds the game's own folder of packs");
      continue;
    }
#if SE_BUILT_Q3
    if (s.fixture) s.map = cc::kFixtureMap;
#endif
    const std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, s.map, error);
    if (!map) {
      lab.fail("ce-games: " + s.id + ": " + error, "next: name a map the install holds");
      continue;
    }
    if (!s.placed) first_start(map->bsp.map, s);
    const std::string game = s.fixture ? "fixture" : s.id;
    table.columns.push_back(game);
    gl::Picture q10;
    Made top;  // quality 10's world, a drawing switch flipped on its picture in turn
    std::vector<gl::Picture> sheet;
    size_t row = 0;
    for (const Ask& a : asks) {
      const auto made_fail = [&](const std::string& what) {
        std::string why = "ce-games: no world of ";
        why.append(s.map).append(" for ").append(what).append(": ").append(error);
        lab.fail(why,
                 "Read the gpu: lines above (games/shooters_edge/client/world/world_draw.cpp). "
                 "Skill: render.");
      };
      if (a.off == nullptr) {
        Made m = make_world(d, files, *map, s, a, w, h, error);
        if (!m.world) return made_fail(a.label);
        gl::Picture got = draw_spot(d, out, m, s, a.quality != 0, w, h);
        lab.metric(game + "." + a.label + ".mean-level", mean_level(got), "0..255", Det::measured);
        if (a.quality == 10) q10 = got, top = std::move(m);
        sheet.push_back(std::move(got));
        continue;
      }
      // Flipped on quality 10's picture first; a switch the world baked when it was made shows
      // nothing so, and is drawn again by a world made with it off.
      bool& flag = top.picture->ce.*(a.off->field);
      const bool was = flag;
      flag = false;
      gl::Picture off = draw_spot(d, out, top, s, true, w, h);
      double change = apart(off, q10);
      flag = was;
      if (change < 0.05) {
        Made m = make_world(d, files, *map, s, a, w, h, error);
        if (!m.world) return made_fail(a.label);
        off = draw_spot(d, out, m, s, true, w, h);
        change = apart(off, q10);
        lab.metric(game + "." + a.label + ".made-again", 1, "0 or 1", Det::measured);
      }
      if (pairs && change >= 0.05) {
        // `--pairs=1`: the switch off and on side by side, for a report's before and after.
        gl::Picture two = gl::create_picture(int(w) * 2 + 30, int(h) + 30, {24, 26, 30});
        gl::draw_text(two, 10, 8, std::string(a.off->id) + " 0", {236, 236, 236});
        gl::draw_text(two, 20 + int(w), 8, std::string(a.off->id) + " 1", {236, 236, 236});
        ls::paste(two, off, 10, 22);
        ls::paste(two, q10, 20 + int(w), 22);
        lab.shot({game + "-" + a.label,
                  std::string(a.off->id) + " OFF AND ON IN " + game + ": " + s.map,
                  "Quality 10 with the switch off (left) and on (right).",
                  "the feature on the right only",
                  {{"map", s.map}}},
                 two, Det::measured);
      }
      lab.metric(game + "." + a.label + ".change", change, "levels", Det::measured);
      table.rows[row++].push_back(ls::fixed(change, 2));
      if (change < 0.05 && std::find(must.begin(), must.end(), a.label) != must.end())
        lab.fail("ce-games: switching " + std::string(a.off->id) + " off changes nothing in " +
                     game + "'s " + s.map + " at quality 10",
                 "That game never reads the switch: find where Quake reads it "
                 "(make find Q=\"" +
                     std::string(a.label) +
                     "\") and give the game's frame the same. Skill: enhance.");
    }
    gl::Picture three = gl::create_picture(int(w) * 3 + 40, int(h) + 30, {24, 26, 30});
    const char* names[3] = {"QUALITY 0", "QUALITY 5", "QUALITY 10"};
    for (size_t k = 0; k < sheet.size() && k < 3; ++k) {
      const int x = 10 + int(k) * (int(w) + 10);
      gl::draw_text(three, x, 8, names[k], {236, 236, 236});
      ls::paste(three, sheet[k], x, 22);
    }
    lab.shot({game + "-qualities",
              "CLASSIC ENHANCE IN " + game + ": " + s.map,
              "The same spot at quality 0 (the original), 5 and 10.",
              "quality 5 and 10 clearly apart from 0, and lit like it",
              {{"map", s.map}}},
             three, Det::measured);
  }
  lab.table(table, Det::measured);
  ls::checked(lab, int(d.errors.load()), 0);
}

const gl::LabSpec kSpec{
    "ce-games",
    gl::LabKind::picture,
    "game:shooters_edge",
    "games/shooters_edge/client/world/world_draw.hpp (the world's frame) under classic enhance's "
    "switches (games/shooters_edge/classic/enhance_switches.hpp)",
    "enhance",
    "Is every enhanced feature drawn in every classic game: does each game's spot differ at "
    "quality 5 and 10 from quality 0, and does switching each feature off change the picture?",
    {{"games", "fixture",
      "<id>=<install>:<map>, ';' between (q1=/games/quake:dm2); fixture: Quake III Arena's test "
      "halls"},
     {"views", "", "x,y,z,yaw,pitch for each game in order, ';' between (else its first start)"},
     {"switches", "",
      "the switches turned off in turn, ',' between (none: every one a world's spot shows)"},
     {"must", "", "switches that must change the picture in every game, ',' between"},
     {"pairs", "0", "1: a picture of each switch that changes the spot, off beside on"},
     {"width", "320", "the frame's width, px"},
     {"height", "240", "the frame's height, px"}},
    "--width=160 --height=120 --switches=r_bloom",
    run};
GE_LAB(kSpec);

}  // namespace
