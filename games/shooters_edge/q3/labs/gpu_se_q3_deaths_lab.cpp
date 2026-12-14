// LAB `se-q3-deaths`: A QUAKE III ARENA PLAYER KILLED BY A ROCKET, ANIMATED BESIDE LIMP. A figure
// stands side on to the eye at one of the map's player starts; a rocket bursts at its chest and it
// dies, the push of the blast in its speed as the server sends it; over a second later a second
// rocket bursts by the corpse. Its death is filmed from where the eye stands, the dying animation
// (`v_ragdoll 0`) beside the limp body (`v_ragdoll 1`, client/ragdolls.hpp: legs, torso and head
// one body, the limbs swept through the map's brushes): a GIF and a sheet of moments.
//
// The scene is staged as a frame's scene (q3/client/q3_scene.hpp), the way the window's client
// fills it from a snapshot: the figure's clips turn to the first death, its speed is the blast's
// push, and each burst is a rocket's. With `--basedir=<folder>` (the folder holding Quake III
// Arena's base folder) it is the player's own maps and figures, for PRIVATE pictures only; without
// it, a set built in memory (classic/content/q3_set_fixture.hpp: the sample halls and a small
// figure), so it runs anywhere.
//
// With `--gore=1` the second rocket bursts the corpse, and with `--gore=2` the first one bursts the
// figure outright (a gib kill), the game's pieces thrown by the blow (`r_gore 0`) beside the figure
// torn from its own model (`r_gore 1`, client/ragdoll_gore.hpp).
//
// Run: `make lab LAB=se-q3-deaths ARGS="--basedir=<folder> --map=q3dm1 --figure=sarge"`.
//
// ge:summary Lab: a Quake III player killed by a rocket, the dying animation beside the limp body
// ge:keywords se-q3-deaths ragdoll v_ragdoll limp-body death quake3 figure rocket gif side-view
// ge:keywords r_gore
// ge:skill shooter labs assets
// ge:test tests/shooters_edge_ragdolls_test.cpp
#include <algorithm>
#include <cmath>
#include <memory>
#include <numbers>
#include <string>
#include <tuple>
#include <vector>

#include "brush/map.hpp"
#include "camera/pose.hpp"
#include "camera/to_view.hpp"
#include "core/libm/libm.hpp"
#include "core/num_text.hpp"
#include "gpu/device.hpp"
#include "gpu/target.hpp"
#include "lab/gif.hpp"
#include "lab/lab.hpp"
#include "lab/labs/explosion_scene.hpp"
#include "shooters_edge/app/look.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/files.hpp"
#include "shooters_edge/client/view.hpp"
#include "shooters_edge/client/world_draw.hpp"
#include "shooters_edge/client/world_fx.hpp"
#include "shooters_edge/client/world_materials.hpp"
#include "shooters_edge/q3/client/q3_adapter.hpp"
#include "shooters_edge/q3/client/q3_scene.hpp"
#include "shooters_edge/q3/defs/q3_defs.hpp"
#include "shooters_edge/q3/defs/q3_set_fixture.hpp"
#include "shooters_edge/q3/labs/gpu_q3_views.hpp"
#include "vfs/zip.hpp"

namespace {

namespace cc = ge::classic::content;
namespace cl = shooters_edge::client;
namespace gc = ge::classic;
namespace gl = ge::lab;
namespace lm = ge::classic::labs;
namespace es = ge::lab::explosion_scene;

constexpr int kLooks = 2;
const char* const kLookNames[kLooks] = {"animated", "limp"};
const char* const kGoreNames[kLooks] = {"r_gore 0", "r_gore 1"};
constexpr int32_t kStepMs = 25;     // a frame drawn
constexpr int32_t kKillMs = 300;    // the rocket that kills it
constexpr int32_t kAgainMs = 1500;  // the rocket by the corpse
constexpr int32_t kBurstShowMs = 600;
constexpr float kAside = 40;      // and to its left
constexpr float kPushBack = 220;  // units a second the first blast throws it back
constexpr float kPushUp = 160;    // and up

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

// The scene at `now_ms`: the figure side on to the eye, alive until kKillMs, then dying; a
// rocket's burst at its chest then, another by the corpse at kAgainMs.
cl::Q3Scene staged(const lm::View& v, int32_t now_ms, uint8_t toggle, float ahead, int gore) {
  cl::Q3Scene scene;
  scene.time_ms = now_ms;
  const double yaw = double(v.eye.yaw) * std::numbers::pi / 180;
  const float ax = float(ge::core::libm::cos(yaw)), ay = float(ge::core::libm::sin(yaw));
  cl::Q3SceneFigure fig;
  fig.entity = 1;
  fig.client = 0;
  // A little to the eye's left: the blast throws it across the picture to the right.
  fig.origin = {v.origin[0] + ax * ahead - ay * kAside, v.origin[1] + ay * ahead + ax * kAside,
                v.origin[2]};
  // Side on: it faces across the eye's way, to the eye's left.
  fig.pose.view = {0, v.eye.yaw + 90, 0};
  fig.pose.now_ms = now_ms;
  fig.weapon = gc::kQ3RocketLauncher;
  const bool dead = now_ms >= kKillMs;
  if (dead) {
    fig.pose.legs_anim = gc::kQ3AnimDeath1 | toggle;
    fig.pose.torso_anim = gc::kQ3AnimDeath1 | toggle;
    fig.pose.dead = true;
    fig.weapon = 0;
    if (now_ms < kKillMs + 100) {
      // The blast's push, as the snapshot after the kill carries it: back from where it faced.
      const double face = double(fig.pose.view[1]) * std::numbers::pi / 180;
      fig.pose.velocity = {-float(ge::core::libm::cos(face)) * kPushBack,
                           -float(ge::core::libm::sin(face)) * kPushBack, kPushUp};
    }
  }
  // Burst (--gore): the body gone from the scene, its gibs where it was.
  const int32_t burst_ms = gore == 2 ? kKillMs : gore == 1 ? kAgainMs : -1;
  if (burst_ms < 0 || now_ms < burst_ms) scene.figures.push_back(fig);
  if (burst_ms >= 0 && now_ms >= burst_ms && now_ms < burst_ms + kBurstShowMs) {
    cl::Q3SceneEffect e;
    e.kind = cl::Q3EffectKind::gibs;
    e.fresh = now_ms < burst_ms + kStepMs;
    e.born_ms = burst_ms;
    e.at = fig.origin;
    scene.effects.push_back(e);
  }
  const auto burst = [&](int32_t at_ms, ge::shooter::Vec3f at) {
    if (now_ms < at_ms || now_ms >= at_ms + kBurstShowMs) return;
    cl::Q3SceneEffect e;
    e.kind = cl::Q3EffectKind::burst;
    e.mark = cl::Q3Mark::burn;
    e.ball = true;
    e.fresh = now_ms < at_ms + kStepMs;
    e.weapon = gc::kQ3RocketLauncher;
    e.born_ms = at_ms;
    e.age = float(now_ms - at_ms) / float(kBurstShowMs);
    e.mark_radius = 64;
    e.at = at;
    scene.effects.push_back(e);
  };
  // Rounds that draw blood on the side the eye sees, before the rocket and as it strikes: the
  // wounds they leave ride the body (q3_wounds.hpp).
  for (const auto& [at_ms, lift, along] :
       {std::tuple{100, 18.0f, 4.0f}, std::tuple{200, 6.0f, -5.0f},
        std::tuple{kKillMs, 12.0f, 0.0f}}) {
    if (now_ms < at_ms || now_ms >= at_ms + kBurstShowMs) continue;
    cl::Q3SceneEffect e;
    e.kind = cl::Q3EffectKind::blood;
    e.fresh = now_ms < at_ms + kStepMs;
    e.owner = fig.client;
    e.born_ms = at_ms;
    e.age = float(now_ms - at_ms) / float(kBurstShowMs);
    e.at = {fig.origin.x - ax * 12 - ay * along, fig.origin.y - ay * 12 + ax * along,
            fig.origin.z + lift};
    scene.effects.push_back(e);
  }
  const double face = double(v.eye.yaw + 90) * std::numbers::pi / 180;
  const float fx = float(ge::core::libm::cos(face)), fy = float(ge::core::libm::sin(face));
  // The first in front of its chest, the second beyond where it lies.
  burst(kKillMs, {fig.origin.x + fx * 24, fig.origin.y + fy * 24, fig.origin.z + 8});
  burst(kAgainMs, {fig.origin.x - fx * (gore == 1 ? 40 : 96),
                   fig.origin.y - fy * (gore == 1 ? 40 : 96), fig.origin.z - 8});
  return scene;
}

void run(gl::Lab& lab) {
  const std::string basedir = lab.arg("basedir");
  std::string map_name = lab.arg("map");
  std::string figure = lab.arg("figure");
  const auto w = uint32_t(lab.arg_num("width")), h = uint32_t(lab.arg_num("height"));
  const double seconds = lab.arg_num("seconds");
  const auto ahead = float(lab.arg_num("ahead"));
  const int gore = int(lab.arg_num("gore"));
  const char* const* look_names = gore > 0 ? kGoreNames : kLookNames;
  const cc::Profile* content = cc::find_profile("q3");
  cl::SearchPath files;
  std::string error;
  bool mounted = content != nullptr;
  if (mounted && basedir.empty()) {
    const auto set = cc::q3_set_fixture(error);
    mounted =
        !set.empty() && cc::add_archive(files, "pak0.pk3", ge::vfs::write_stored_zip(set), error);
    map_name = cc::kFixtureMap;
    figure = "sarge";
  } else if (mounted) {
    mounted = cc::open_game_dir(basedir, std::string(content->base_dir), files, error, *content);
  }
  if (!mounted) {
    lab.fail("se-q3-deaths: the files did not mount: " + error,
             "next: point --basedir at the folder that holds the game's own folder of packs");
    return;
  }
  const std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, map_name, error);
  if (!map || map->bsp.map.family != ge::brush::Family::v46) {
    lab.fail("se-q3-deaths: no Quake III Arena map " + map_name + ": " + error,
             "next: name one of the game's own maps (--map=q3dm1)");
    return;
  }
  const std::vector<lm::View> views = lm::starts_of(map->bsp.map, map_name, 1);
  if (views.empty()) {
    lab.fail("se-q3-deaths: " + map_name + " has no place to stand",
             "next: name a map with player starts");
    return;
  }
  lm::View v = views.front();
  v.eye.pitch += float(lab.arg_num("pitch"));
  auto device = ge::gpu::create_device({.label = "se-q3-deaths", .validation = 1});
  if (!device) {
    lab.note("No GPU adapter on this machine: no pictures (install Mesa's Vulkan drivers).");
    return;
  }
  ge::gpu::Device& d = *device;
  ge::gpu::Target out = ge::gpu::create_target(d, "se-q3-deaths.final", w, h);
  cl::WorldDrawPtr drawn[kLooks];
  const std::vector<std::string> figure_files{figure + "/default"};
  shooters_edge::look::Picture pictures[kLooks];  // the draws read them every frame
  for (int k = 0; k < kLooks; ++k) {
    shooters_edge::look::Picture& picture = pictures[k];
    picture.classic = false;
    picture.ce.ragdolls = gore > 0 || k == 1;
    picture.ragdoll_gibs = gore > 0;
    picture.gore = gore > 0 && k == 1;
    picture.fill_shadows = lab.arg_num("fill-shadows");
    cl::ModelLoad models;
    models.figures = figure_files;
    drawn[k] = cl::create_world_draw(d, files, *map, w, h, wgpu::TextureFormat::RGBA8Unorm, picture,
                                     {}, error, models, cl::q3_adapter());
    if (!drawn[k]) {
      std::string what = "se-q3-deaths: no world of ";
      what.append(map_name).append(": ").append(error);
      lab.fail(what, "Read the gpu: lines above. Skill: render.");
      return;
    }
  }
  const std::vector<std::string> figure_names{figure};
  const std::vector<std::string> figure_skins(1);
  std::vector<gl::Picture> gif;
  std::vector<std::vector<gl::Picture>> moments;
  const auto end_ms = int32_t(seconds * 1000);
  for (int32_t now = 0; now <= end_ms; now += kStepMs) {
    const cl::Q3Scene scene = staged(v, now, 0, ahead, gore);
    cl::FxFrame fx;
    fx.q3 = &scene;
    fx.q3_figures = figure_names;
    fx.q3_skins = figure_skins;
    const ge::render::FrameView view = frame_view(v.eye, double(now) / 1000);
    ge::ui::DrawList overlay;
    overlay.begin(int(w), int(h));
    std::vector<gl::Picture> row;
    for (int k = 0; k < kLooks; ++k) {
      cl::draw_world(d, *drawn[k], view, fx, nullptr, double(kStepMs) / 1000, overlay, out.view);
      if (now % 50 != 0) continue;
      const ge::gpu::Image img = ge::gpu::read_now(d, out);
      row.push_back(gl::Picture{int(img.width), int(img.height), img.rgba});
    }
    if (row.size() != size_t(kLooks)) continue;
    std::vector<std::string> names(look_names, look_names + kLooks);
    gif.push_back(es::sheet_of(row, names, kLooks));
    moments.push_back(row);
  }
  lab.metric("limp.things", double(cl::world_materials_stats(*drawn[1]).things), "count",
             gl::Det::measured);
  if (moments.empty()) return;
  std::vector<gl::Picture> sheet;
  std::vector<std::string> names;
  const int32_t burst_ms = gore == 2 ? kKillMs : kAgainMs;
  const int32_t last = gore > 0 ? burst_ms + 1800 : burst_ms + 900;  // the blood's cloud gone
  for (const int32_t at : {burst_ms - 100, burst_ms + 100, burst_ms + 400, last}) {
    const size_t i = std::min(moments.size() - 1, size_t(at / 50));
    for (int k = 0; k < kLooks; ++k) {
      sheet.push_back(moments[i][size_t(k)]);
      names.push_back(std::string(look_names[k]) + "  " +
                      ge::core::num::to_fixed(double(int32_t(i) * 50 - kKillMs) / 1000, 2) + " s");
    }
  }
  lab.shot({"sheet",
            "A Quake III player killed by a rocket",
            figure + " on " + map_name +
                " killed by a rocket bursting at its chest, a second rocket by the corpse later; "
                "its dying animation (v_ragdoll 0) beside the limp body (v_ragdoll 1).",
            "the body thrown back by the blast, lying on the floor, pushed again by the second",
            {{"map", map_name}, {"figure", figure}}},
           es::sheet_of(sheet, names, kLooks), gl::Det::measured);
  lab.attach("death.gif", gl::encode_gif_frames(gif, 5), gl::Det::measured);
}

const gl::LabSpec kSpec{
    "se-q3-deaths",
    gl::LabKind::picture,
    "game:shooters_edge",
    "A Quake III Arena player killed by a rocket: the dying animation beside the limp body "
    "(v_ragdoll, client/ragdolls.hpp over a map's brushes)",
    "shooter",
    "Does a Quake III player killed by a blast fall limp the way it was thrown, lie on the "
    "floor and move again when another blast goes off by it?",
    {{"basedir", "", "the folder holding Quake III Arena's base folder (empty: the sample set)"},
     {"map", "q3dm1", "the map, with --basedir"},
     {"figure", "sarge", "the figure, with --basedir"},
     {"seconds", "2.4", "how long it is filmed"},
     {"ahead", "160", "units from the eye to the figure"},
     {"gore", "0",
      "1: the second rocket bursts the corpse, 2: the first bursts it outright; "
      "r_gore 0 beside 1"},
     {"pitch", "0", "degrees the eye looks further down than the start's"},
     {"fill-shadows", "0", "1: every map light throws the figures' shadows (r_fill_shadows)"},
     {"width", "400", "the picture's width"},
     {"height", "250", "the picture's height"}},
    "--seconds=0.6 --width=160 --height=100",
    run,
};

GE_LAB(kSpec);

}  // namespace
