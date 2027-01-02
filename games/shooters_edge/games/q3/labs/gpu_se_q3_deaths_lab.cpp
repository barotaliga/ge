// LAB `se-q3-deaths`: A QUAKE III ARENA PLAYER KILLED BY A ROCKET, ANIMATED BESIDE FALLEN. A figure
// stands side on to the eye at one of the map's player starts; a rocket bursts at its chest and it
// dies, the push of the blast in its speed as the server sends it; over a second later a second
// rocket bursts by the corpse. Its death is filmed from where the eye stands, the dying animation
// (`v_ragdoll 0`) beside the fallen body (`v_ragdoll 1`, games/q3/client/q3_fallen.hpp: legs, torso
// and head one body, the limbs swept through the map's brushes): a GIF and a sheet of moments.
//
// The scene is staged as a frame's scene (games/q3/client/q3_scene.hpp), the way the window's
// client fills it from a snapshot: the figure's clips turn to the first death, its speed is the
// blast's push, and each burst is a rocket's. With `--basedir=<folder>` (the folder holding Quake
// III Arena's base folder) it is the player's own maps and figures, for PRIVATE pictures only;
// without it, a set built in memory (classic/content/q3_set_fixture.hpp: the sample halls and a
// small figure), so it runs anywhere.
//
// With `--gib=1` the second rocket bursts the corpse, and with `--gib=2` the first one bursts the
// figure outright: the game's own thrown pieces beside the figure torn apart.
//
// With `--deathcam=1` the figure is the viewer's own, filmed from his eyes at v_deathcam 0, 1 and 2
// (client/view/death_view.hpp): killed, or burst outright with `--gib=2`.
//
// Run: `make lab LAB=se-q3-deaths ARGS="--basedir=<folder> --map=q3dm1 --figure=sarge"`.
//
// ge:summary Lab: a Quake III player killed by a rocket, the dying animation beside the fallen body
// ge:keywords se-q3-deaths ragdoll v_ragdoll fallen-body death quake3 figure rocket gif side-view
// ge:keywords gib v_deathcam death-camera
// ge:skill shooter labs assets
// ge:test tests/shooters_edge_q3_things_test.cpp
#include <algorithm>
#include <cmath>
#include <memory>
#include <numbers>
#include <string>
#include <tuple>
#include <vector>

#include "bsp/map.hpp"
#include "camera/pose.hpp"
#include "camera/to_view.hpp"
#include "console/console.hpp"
#include "core/libm/libm.hpp"
#include "core/num_text.hpp"
#include "detail/vec.hpp"
#include "gpu/device.hpp"
#include "gpu/target.hpp"
#include "lab/gif.hpp"
#include "lab/lab.hpp"
#include "lab/labs/explosion_scene.hpp"
#include "shooters_edge/app/look.hpp"
#include "shooters_edge/classic/content/files.hpp"
#include "shooters_edge/classic/content/profile.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/view/death_view.hpp"
#include "shooters_edge/client/view/view.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/client/world/world_materials.hpp"
#include "shooters_edge/games/q3/client/q3_adapter.hpp"
#include "shooters_edge/games/q3/client/q3_fallen.hpp"
#include "shooters_edge/games/q3/client/q3_scene.hpp"
#include "shooters_edge/games/q3/defs/q3_defs.hpp"
#include "shooters_edge/games/q3/defs/q3_move.hpp"
#include "shooters_edge/games/q3/defs/q3_set_fixture.hpp"
#include "shooters_edge/labs/gpu_world_views.hpp"
#include "vfs/zip.hpp"

namespace {

// A standing player's eye over the origin, where a view is taken from.
constexpr float kStandingEye = ge::classic::kQ3ViewStand;

namespace cc = ge::classic::content;
namespace cl = shooters_edge::client;
namespace gc = ge::classic;
namespace gl = ge::lab;
namespace lm = ge::classic::labs;
namespace es = ge::lab::explosion_scene;

constexpr int kLooks = 2;
const char* const kLookNames[kLooks] = {"animated", "fallen"};
constexpr int32_t kStepMs = 25;     // a frame drawn
constexpr int32_t kKillMs = 300;    // the rocket that kills it
constexpr int32_t kAgainMs = 1500;  // the rocket by the corpse
constexpr int32_t kBurstShowMs = 600;
constexpr float kAside = 40;      // and to its left
constexpr float kPushBack = 220;  // units a second the first blast throws it back
constexpr float kPushUp = 160;    // and up
constexpr double kFollow = 0.2;   // of the way to the body the eye turns a frame (--follow)

using lm::frame_view;

// The scene at `now_ms`: the figure side on to the eye, alive until kKillMs, then dying; a
// rocket's burst at its chest then, another by the corpse at kAgainMs.
cl::Q3Scene staged(const lm::View& v, int32_t now_ms, uint8_t toggle, float ahead, int gib) {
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
  // Burst (--gib): the body gone from the scene, its gibs where it was.
  const int32_t burst_ms = gib == 2 ? kKillMs : gib == 1 ? kAgainMs : -1;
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
  burst(kAgainMs, {fig.origin.x - fx * (gib == 1 ? 40 : 96),
                   fig.origin.y - fy * (gib == 1 ? 40 : 96), fig.origin.z - 8});
  return scene;
}

// --deathcam=1: the figure is the viewer's own, filmed from his eyes at v_deathcam 0, 1 and 2
// (client/view/death_view.hpp), his fallen body drawn by the game's drawer (`ThingsHead`): killed
// (--gib=0) the eye rides its head bone, burst (--gib=2) the skull the burst threw. Alive his eye
// stands 26 units over him looking his way; dead the classic view drops to 16 under his origin.
void film_deathcam(gl::Lab& lab, ge::gpu::Device& d, ge::gpu::Target& out,
                   const cl::SearchPath& files, const cl::LoadedMap& map, const lm::View& v,
                   const std::string& figure, const std::string& map_name, uint32_t w, uint32_t h,
                   double seconds, float ahead, int gib) {
  constexpr int kModes = 3;
  cl::WorldDrawPtr drawn[kModes];
  shooters_edge::look::Picture pictures[kModes];
  std::string error;
  const std::vector<std::string> figure_files{figure + "/default"};
  for (int k = 0; k < kModes; ++k) {
    pictures[k].classic = false;
    pictures[k].ce.ragdolls = true;
    pictures[k].fill_shadows = lab.arg_num("fill-shadows");
    cl::ModelLoad models;
    models.figures = figure_files;
    drawn[k] = cl::create_world_draw(d, files, map, w, h, wgpu::TextureFormat::RGBA8Unorm,
                                     pictures[k], {}, error, models, cl::q3_adapter());
    if (!drawn[k]) {
      std::string what = "se-q3-deaths: no world of ";
      what.append(map_name).append(": ").append(error);
      lab.fail(what, "Read the gpu: lines above. Skill: render.");
      return;
    }
  }
  cl::wait_q3_makeups();
  const std::vector<std::string> figure_names{figure};
  const std::vector<std::string> figure_skins(1);
  cl::DeathView dv[kModes];
  std::vector<std::vector<gl::Picture>> moments;
  std::vector<gl::Picture> gif;
  double turned[kModes] = {0, 0, 0}, off[kModes] = {-1, -1, -1};
  bool rode[kModes] = {false, false, false};
  const auto end_ms = int32_t(seconds * 1000);
  for (int32_t now = 0; now <= end_ms; now += kStepMs) {
    cl::Q3Scene scene = staged(v, now, 0, ahead, gib);
    for (cl::Q3SceneFigure& f : scene.figures) f.own = true;
    const bool dead = now >= kKillMs;
    const cl::Q3SceneFigure me = staged(v, 0, 0, ahead, 0).figures.front();
    std::vector<gl::Picture> row;
    for (int k = 0; k < kModes; ++k) {
      cl::FxFrame fx;
      fx.q3 = &scene;
      fx.q3_figures = figure_names;
      fx.q3_skins = figure_skins;
      fx.own_dead = dead;
      fx.own_body = cl::death_view_wants_body(k, dead);
      ge::camera::Pose pose;
      pose.eye = cl::engine_point({me.origin.x, me.origin.y, me.origin.z + (dead ? -16.f : 26.f)});
      pose.yaw = cl::engine_heading(me.pose.view[1]);
      pose.fov_y = double(v.eye.fov_y) * std::numbers::pi / 180;
      ge::render::FrameView view;
      pose.near_m = view.near_m;
      ge::camera::to_frame_view(pose, view);
      view.time_s = double(now) / 1000;
      fx.own_head = &dv[k].drawn;
      const cl::ThingsHead head = dv[k].drawn;
      const bool drawer = cl::death_view_drawn(dv[k]) != nullptr;
      cl::death_view(dv[k], k,
                     {.entity = me.entity, .dead = dead, .things = cl::death_view_drawn(dv[k])},
                     double(now) / 1000, view);
      rode[k] = rode[k] || dv[k].active;
      if (dv[k].active && drawer) {
        const double* e = head.body ? head.eye : nullptr;
        const ge::core::Vec3 p = e != nullptr
                                     ? ge::core::Vec3{e[0], e[1], e[2]}
                                     : cl::engine_point({head.at[0], head.at[1], head.at[2]});
        off[k] = ge::core::hypot3(view.eye[0] - p.x, view.eye[1] - p.y, view.eye[2] - p.z);
        const ge::core::Quat q =
            dv[k].gib ? dv[k].tumble
                      : ge::core::Quat{head.turn[0], head.turn[1], head.turn[2], head.turn[3]};
        turned[k] = std::max(turned[k], 2 * ge::core::libm::acos(std::min(1.0, std::fabs(q.w))) *
                                            180 / std::numbers::pi);
      }
      ge::ui::DrawList overlay;
      overlay.begin(int(w), int(h));
      cl::draw_world(d, *drawn[k], view, fx, nullptr, double(kStepMs) / 1000, overlay, out.view);
      if (now % 50 != 0) continue;
      const ge::gpu::Image img = ge::gpu::read_now(d, out);
      row.push_back(gl::Picture{int(img.width), int(img.height), img.rgba});
    }
    if (row.size() != size_t(kModes)) continue;
    const std::vector<std::string> names{"v_deathcam 0", "v_deathcam 1", "v_deathcam 2"};
    gif.push_back(es::sheet_of(row, names, kModes));
    moments.push_back(row);
  }
  for (int k = 0; k < kModes; ++k) {
    const std::string m = "deathcam" + std::to_string(k);
    lab.metric(m + ".rode", rode[k] ? 1 : 0, "", gl::Det::measured);
    lab.metric(m + ".eye_off_head_m", off[k], "m", gl::Det::measured);
    lab.metric(m + ".head_turn_deg", turned[k], "deg", gl::Det::measured);
  }
  if (moments.empty()) return;
  std::vector<gl::Picture> sheet;
  std::vector<std::string> names;
  for (int k = 0; k < kModes; ++k)
    for (const int32_t at : {kKillMs - 100, kKillMs + 200, kKillMs + 500, kKillMs + 1000, end_ms}) {
      const size_t i = std::min(moments.size() - 1, size_t(at / 50));
      sheet.push_back(moments[i][size_t(k)]);
      names.push_back("v_deathcam " + std::to_string(k) + "  " +
                      ge::core::num::to_fixed(double(int32_t(i) * 50 - kKillMs) / 1000, 2) + " s");
    }
  lab.shot({"deathcam",
            "A Quake III player's own death at each v_deathcam",
            figure + " on " + map_name +
                (gib == 2 ? " burst outright by a rocket" : " killed by a rocket at the chest") +
                ", seen from his own eyes: a row a v_deathcam (0, 1, 2), moments across.",
            gib == 2 ? "1: on the flying skull, level; 2: tumbling with it"
                     : "1: on the fallen body's head, level; 2: turning with it",
            {{"map", map_name}, {"figure", figure}}},
           es::sheet_of(sheet, names, 5), gl::Det::measured);
  lab.attach("deathcam.gif", gl::encode_gif_frames(gif, 5), gl::Det::measured);
}

// The eye of `view` turned after the first body lying or falling in `bodies` (--follow=1); `look`,
// world m, comes after it with a little lag.
void turn_after(const cl::FallenBodies* bodies, ge::core::Vec3& look, ge::render::FrameView& view) {
  if (bodies != nullptr) {
    const auto body = std::ranges::find_if(bodies->bodies, [](const auto& b) { return b.used; });
    if (body != bodies->bodies.end()) {
      const ge::core::Vec3 m = cl::fallen_middle(*body);
      look = ge::detail::add(look, ge::detail::mul(ge::detail::sub(m, look), kFollow));
    }
  }
  const ge::core::Vec3 way =
      ge::detail::sub(look, ge::core::Vec3{view.eye[0], view.eye[1], view.eye[2]});
  view.heading = ge::core::libm::atan2(way.x, way.z);
  view.pitch = ge::core::libm::atan2(way.y, ge::core::hypot(way.x, way.z));
}

void run(gl::Lab& lab) {
  const std::string basedir = lab.arg("basedir");
  std::string map_name = lab.arg("map");
  std::string figure = lab.arg("figure");
  const auto w = uint32_t(lab.arg_num("width")), h = uint32_t(lab.arg_num("height"));
  const double seconds = lab.arg_num("seconds");
  const auto ahead = float(lab.arg_num("ahead"));
  const int gib = int(lab.arg_num("gib"));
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
  if (!map || map->bsp.map.family != ge::bsp::Family::v46) {
    lab.fail("se-q3-deaths: no Quake III Arena map " + map_name + ": " + error,
             "next: name one of the game's own maps (--map=q3dm1)");
    return;
  }
  const std::vector<lm::View> views = lm::starts_of(map->bsp.map, map_name, 1, kStandingEye);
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
  if (lab.arg_num("deathcam") > 0) {
    film_deathcam(lab, d, out, files, *map, v, figure, map_name, w, h, seconds, ahead, gib);
    return;
  }
  cl::WorldDrawPtr drawn[kLooks];
  const std::vector<std::string> figure_files{figure + "/default"};
  shooters_edge::look::Picture pictures[kLooks];  // the draws read them every frame
  for (int k = 0; k < kLooks; ++k) {
    shooters_edge::look::Picture& picture = pictures[k];
    ge::console::Console con;  // the runner's --cvars, on both looks
    shooters_edge::look::add_picture_cvars(con, picture);
    con.execute(lab.cvars());
    picture.classic = false;
    picture.ce.ragdolls = k == 1;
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
  cl::wait_q3_makeups();
  const std::vector<std::string> figure_names{figure};
  const std::vector<std::string> figure_skins(1);
  std::vector<gl::Picture> gif;
  std::vector<std::vector<gl::Picture>> moments;
  const auto end_ms = int32_t(seconds * 1000);
  // The fallen body's sprays of blood are every game's (client/effects/world_fx_corpses.cpp),
  // stepped beside the scene as the window's effects step does.
  cl::FxState blood;
  blood.on = cl::fx_switches(pictures[1]);
  blood.models = &cl::world_models(*drawn[1]);
  const bool follow = lab.arg_num("follow") > 0;
  ge::core::Vec3 look = cl::q3_to_world(staged(v, 0, 0, ahead, 0).figures.front().origin);
  for (int32_t now = 0; now <= end_ms; now += kStepMs) {
    const cl::Q3Scene scene = staged(v, now, 0, ahead, gib);
    cl::FxFrame fx;
    fx.q3 = &scene;
    fx.q3_figures = figure_names;
    fx.q3_skins = figure_skins;
    const ge::render::FrameView still = frame_view(v.eye, double(now) / 1000);
    ge::render::FrameView turned = still;  // only the fallen body goes anywhere
    if (follow) turn_after(blood.models->things_fallen, look, turned);
    ge::ui::DrawList overlay;
    overlay.begin(int(w), int(h));
    std::vector<gl::Picture> row;
    for (int k = 0; k < kLooks; ++k) {
      if (k == 1) cl::step_corpses({}, blood, double(now) / 1000, fx);
      cl::draw_world(d, *drawn[k], k == 1 ? turned : still, fx, nullptr, double(kStepMs) / 1000,
                     overlay, out.view);
      if (now % 50 != 0) continue;
      const ge::gpu::Image img = ge::gpu::read_now(d, out);
      row.push_back(gl::Picture{int(img.width), int(img.height), img.rgba});
    }
    if (row.size() != size_t(kLooks)) continue;
    std::vector<std::string> names(kLookNames, kLookNames + kLooks);
    gif.push_back(es::sheet_of(row, names, kLooks));
    moments.push_back(row);
  }
  lab.metric("fallen.things", double(cl::world_materials_stats(*drawn[1]).things), "count",
             gl::Det::measured);
  if (moments.empty()) return;
  std::vector<gl::Picture> sheet;
  std::vector<std::string> names;
  const int32_t burst_ms = gib == 2 ? kKillMs : kAgainMs;
  const int32_t last = gib > 0 ? burst_ms + 1800 : burst_ms + 900;  // the blood's cloud gone
  for (const int32_t at : {burst_ms - 100, burst_ms + 100, burst_ms + 400, last}) {
    const size_t i = std::min(moments.size() - 1, size_t(at / 50));
    for (int k = 0; k < kLooks; ++k) {
      sheet.push_back(moments[i][size_t(k)]);
      names.push_back(std::string(kLookNames[k]) + "  " +
                      ge::core::num::to_fixed(double(int32_t(i) * 50 - kKillMs) / 1000, 2) + " s");
    }
  }
  lab.shot({"sheet",
            "A Quake III player killed by a rocket",
            figure + " on " + map_name +
                " killed by a rocket bursting at its chest, a second rocket by the corpse later; "
                "its dying animation (v_ragdoll 0) beside the fallen body (v_ragdoll 1).",
            "the body thrown back by the blast, lying on the floor, pushed again by the second",
            {{"map", map_name}, {"figure", figure}}},
           es::sheet_of(sheet, names, kLooks), gl::Det::measured);
  lab.attach("death.gif", gl::encode_gif_frames(gif, 5), gl::Det::measured);
}

const gl::LabSpec kSpec{
    "se-q3-deaths",
    gl::LabKind::picture,
    "game:shooters_edge",
    "A Quake III Arena player killed by a rocket: the dying animation beside the fallen body "
    "(v_ragdoll, games/q3/client/q3_fallen.hpp over a map's brushes)",
    "shooter",
    "Does a Quake III player killed by a blast fall the way it was thrown, lie on the "
    "floor and move again when another blast goes off by it?",
    {{"basedir", "", "the folder holding Quake III Arena's base folder (empty: the sample set)"},
     {"map", "q3dm1", "the map, with --basedir"},
     {"figure", "sarge", "the figure, with --basedir"},
     {"seconds", "2.4", "how long it is filmed"},
     {"ahead", "160", "units from the eye to the figure"},
     {"gib", "0", "1: the second rocket bursts the corpse, 2: the first bursts it outright"},
     {"pitch", "0", "degrees the eye looks further down than the start's"},
     {"follow", "0", "1: the eye turns after the fallen body"},
     {"deathcam", "0",
      "1: the figure is the viewer's own, seen from his eyes at v_deathcam 0, 1 and 2"},
     {"fill-shadows", "0", "1: every map light throws the figures' shadows (r_fill_shadows)"},
     {"width", "400", "the picture's width"},
     {"height", "250", "the picture's height"}},
    "--seconds=0.6 --width=160 --height=100",
    run,
};

GE_LAB(kSpec);

}  // namespace
