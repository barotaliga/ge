// LAB `se-q3-slime`: WHAT A QUAKE III ARENA MAP'S SLIME DOES TO WHAT GOES IN IT. An armour, a body
// burst apart over it (the game's own ten pieces, games/q3/client/q3_gibs.hpp) and a dead player
// let fall into the map's pool, a rail shot through it and a rocket's blast on it, drawn by the
// window in the modern look and filmed with its sound (shooters_edge/labs/slime_cast.hpp, which the
// other games' `se-wade --things` plays too).
//
// With `--basedir=<folder>` (the folder holding Quake III Arena's base folder) it is the player's
// own maps and figures, for PRIVATE pictures only; without it there is nothing to show and it only
// says so (the smoke run).
//
// `--runner=1` films someone running to and fro through the pool instead.
//
// Run: `make lab LAB=se-q3-slime ARGS="--basedir=<folder> --map=q3dm11"`.
//
// ge:summary Lab: a body, its gibs, an armour, a rail and a rocket in a Quake III map's slime
// ge:keywords lab se-q3-slime quake3 slime acid corpse gibs item rail rocket film
// ge:skill shooter labs water
// ge:test tests/shooters_edge_q3_things_test.cpp
#include <cstdio>
#include <string>
#include <vector>

#include "core/num.hpp"
#include "lab/lab.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/games/q3/client/q3_adapter.hpp"
#include "shooters_edge/games/q3/client/q3_scene.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge/labs/slime_cast.hpp"

namespace {

namespace cc = ge::classic::content;
namespace cl = shooters_edge::client;
namespace gc = ge::classic;
namespace gl = ge::lab;
namespace sl = shooters_edge::labs;

void run(gl::Lab& lab) {
  const std::string& basedir = lab.arg("basedir");
  if (basedir.empty()) {
    lab.note("no --basedir: nothing is drawn (Quake III Arena's own maps hold its slime)");
    return;
  }
  const cc::Profile* content = cc::find_profile("q3");
  cl::SearchPath files;
  std::string error;
  if (content == nullptr ||
      !cc::open_game_dir(basedir, std::string(content->base_dir), files, error, *content)) {
    lab.fail("se-q3-slime: the files did not mount: " + error,
             "Point --basedir at the folder that holds the game's own folder. Skill: classic.");
    return;
  }
  const std::string figure = lab.arg("figure");
  const std::vector<std::string> names = {figure};
  cl::Q3Scene scene;
  int32_t burst_ms = -1;
  sl::SlimeStage s;
  s.runner = lab.arg_num("runner") != 0;
  s.lava = lab.arg("in") == "lava";
  s.id = std::string(s.runner ? "run-q3" : "things-q3") + (s.lava ? "-lava" : "");
  s.game = "Quake III";
  s.map = lab.arg("map");
  s.adapter = &cl::q3_adapter();
  s.models = {""};
  s.figures = {figure + "/default"};
  s.wade = 6;  // its open pools are puddles, 8 units deep: what falls in lies on their floor
  s.item_rest = 7;
  s.item_what = "an armour hung over it";  // the game's items turn in the air
  s.body_rest = 16;
  s.own_shots = true;
  s.near = lab.arg("spot") != "";
  if (s.near && std::sscanf(lab.arg("spot").c_str(), "%f,%f", &s.spot[0], &s.spot[1]) != 2) {
    lab.fail("se-q3-slime: --spot=" + lab.arg("spot") + " is no place",
             "Give it as x,y in map units. Skill: labs.");
    return;
  }
  s.place = [&](const sl::SlimeCast& c, double t, cl::FxFrame& fx) {
    scene = {};
    scene.time_ms = ge::core::num::to_int32(ge::core::num::round(t * 1000));
    if (c.item.there)
      scene.items.push_back({.entity = 70,
                             .item = gc::q3_find_item("item_armor_body"),
                             .origin = {c.item.now.x, c.item.now.y, c.item.now.z}});
    if (!c.gib.there) burst_ms = -1;
    if (c.gib.there) {
      const bool fresh = burst_ms < 0;
      if (fresh) burst_ms = scene.time_ms;
      scene.effects.push_back({.kind = cl::Q3EffectKind::gibs,
                               .fresh = fresh,
                               .born_ms = burst_ms,
                               .age = float(scene.time_ms - burst_ms) / 5000.0f,
                               .at = {c.gib.x, c.gib.y, c.gib.now.z}});
    }
    if (c.body.there) {
      cl::Q3SceneFigure body;
      body.entity = 40;  // a body left behind, no player's own number
      body.origin = c.body.now;
      body.pose.view = {0, 40, 0};
      body.pose.now_ms = scene.time_ms;
      body.pose.legs_anim = body.pose.torso_anim = gc::kQ3AnimDead1;
      body.pose.dead = true;
      scene.figures.push_back(body);
    }
    if (c.runs) {
      cl::Q3SceneFigure runner;
      runner.entity = runner.client = 1;
      runner.origin = {c.runner.x, c.runner.y, c.runner.z + 24};  // its feet that far under it
      runner.pose.view = {0, c.runner_yaw, 0};
      runner.pose.now_ms = scene.time_ms;
      runner.pose.legs_anim = gc::kQ3LegsRun;
      runner.pose.torso_anim = gc::kQ3TorsoStand;
      runner.weapon = gc::kQ3RocketLauncher;
      scene.figures.push_back(runner);
    }
    const auto shot = [&](const sl::SlimeShot& q, cl::Q3SceneEffect e, double life_s) {
      const double age_s = c.rt - q.at_s;
      if (!q.there || age_s > life_s) return;
      e.fresh = age_s < 1.0 / 30;
      e.born_ms = scene.time_ms - int32_t(age_s * 1000);
      e.age = float(age_s / life_s);
      scene.effects.push_back(e);
    };
    shot(c.rail,
         {.kind = cl::Q3EffectKind::rail,
          .weapon = gc::kQ3Railgun,
          .colour = {0.2f, 0.9f, 1.0f},
          .at = c.rail.from,
          .to = c.rail.to},
         0.4);
    shot(c.rocket,
         {.kind = cl::Q3EffectKind::burst,
          .ball = true,
          .weapon = gc::kQ3RocketLauncher,
          .light_reach = 300,
          .at = c.rocket.to},
         1.0);
    fx.q3 = &scene;
    fx.q3_figures = names;
  };
  sl::film_slime(lab, files, s);
}

const gl::LabSpec kSpec{
    "se-q3-slime",
    gl::LabKind::picture,
    "game:shooters_edge",
    "a Quake III Arena map's slime and what is thrown in it (client/world/acid_things.hpp over the "
    "game's own drawer, games/q3/client/q3_things.hpp)",
    "shooter",
    "Does a Quake III map's slime boil, stain and spit round a body, its pieces, an armour, a rail "
    "and a rocket's blast?",
    {{"basedir", "", "the folder holding Quake III Arena's base folder (empty: nothing drawn)"},
     {"map", "q3dm11", "with --basedir: a map with a slime pool"},
     {"in", "slime", "slime or lava: the pool (with --map and --spot to suit)"},
     {"spot", "930,-120", "with --basedir: the pool by this place, x,y in map units (empty: any)"},
     {"runner", "0", "1: someone running through the pool in place of all that falls in"},
     {"figure", "sarge", "with --basedir: the body's figure"},
     {"width", "800", "the frame's width, px"},
     {"height", "500", "the frame's height, px"},
     {"film-frames", "0",
      "1: the film's every frame as a PNG too, at the frame's size, 30 a second"}},
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
