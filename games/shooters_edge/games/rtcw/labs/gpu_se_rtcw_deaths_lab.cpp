// LAB `se-rtcw-deaths`: CHARACTERS KILLED, THE GAME'S OWN DEATH BESIDE THE FALLEN BODY. A row of
// the characters named stands before one of the map's starts (or at --spot); at the same moment
// each is struck and dies: by a rifle's round in the chest, by a rocket that bursts at its feet, or
// blown apart. Filmed from the eye with `v_ragdoll 0` and with `v_ragdoll 1` (gpu_rtcw_fallen.hpp):
// a sheet of moments, a line a look.
//
// It answers whether each character's bones were found (those without are named), and whether its
// body bends where a body bends, lies on the floor and keeps its clothes on.
//
// `--jump` seeks instead, as in a recording: from just before they are struck to that many seconds
// after, where the clock then stands (paused). The upper line is drawn with the jump untold, the
// lower with it told: nobody may stand there dead.
//
// It needs the player's own packs (`--content`, the folder holding main/); without them it notes so
// and draws nothing.
//
// ge:summary Lab: Return to Castle Wolfenstein characters killed, own death beside the fallen body
// ge:keywords lab se-rtcw-deaths rtcw ragdoll v_ragdoll fallen-body death gib characters bones
// ge:skill shooter labs assets
// ge:test tests/rtcw_looks_test.cpp

#include <algorithm>
#include <cmath>
#include <format>
#include <memory>
#include <numbers>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "bsp/trace.hpp"
#include "console/console.hpp"
#include "core/libm/libm.hpp"
#include "core/num_text.hpp"
#include "gpu/device.hpp"
#include "gpu/target.hpp"
#include "lab/lab.hpp"
#include "lab/labs/explosion_scene.hpp"
#include "shooters_edge/app/look.hpp"
#include "shooters_edge/client/content/files.hpp"
#include "shooters_edge/client/effects/world_fx.hpp"
#include "shooters_edge/client/world/world_draw.hpp"
#include "shooters_edge/games/rtcw/client/gpu_rtcw_fallen.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_adapter.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_corpse_marks.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_cvars_map.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_cvars_play.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_effects.hpp"
#include "shooters_edge/games/rtcw/client/rtcw_scene.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_contents.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_figure_load.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_numbers.hpp"
#include "shooters_edge/games/rtcw/labs/rtcw_lab_files.hpp"
#include "shooters_edge/labs/gpu_world_views.hpp"
#include "shooters_edge/menu/quality.hpp"
#include "ui/draw.hpp"

namespace {

namespace cl = shooters_edge::client;
namespace gc = ge::classic;
namespace gl = ge::lab;
namespace lm = ge::classic::labs;
using gl::Det;

constexpr float kStandingEye = 40;
constexpr int32_t kStepMs = 25;
constexpr int32_t kKillMs = 400;
constexpr float kApart = 64;  // units between two of the row
constexpr double kRadians = std::numbers::pi / 180;

constexpr int32_t kHatOff = 0x8000;  // a figure's flag: its hat fell off

enum class Struck : uint8_t { kRound, kBlast, kPieces };

struct Staging {
  Struck by = Struck::kRound;
  int32_t rise_ms = 0;   // up again by their own clip from here, 0 never
  int32_t apart_ms = 0;  // the bodies are blown apart where they lie, 0 never
  bool burns = false, hatless = false, night = false;
};

struct Stood {
  std::string line;  // "model/skin/head"
  float at[3] = {};
  int32_t rests = 0, dies = 0, rises = 0;  // its clips
};

// The first of `names` in the figure's table, 0 none.
int32_t clip_of(const gc::RtcwFigure& f, std::initializer_list<std::string_view> names) {
  for (const std::string_view name : names)
    for (size_t n = 0; f.has_table && n < f.table.clips.size(); ++n)
      if (f.table.clips[n].name.starts_with(name)) return int32_t(n);
  return 0;
}

// The row's scene at `now`: on their feet, then struck and dead, and from `rise_ms` up again by
// their own clip, as a medic's patient or a zombie.
cl::RtcwScene staged(const std::vector<Stood>& row, float yaw, int32_t now, const Staging& how) {
  const auto [by, rise_ms, apart_ms, burns, hatless, night] = how;
  cl::RtcwScene scene;
  scene.time_ms = now;
  scene.night = night;
  const bool risen = rise_ms > 0 && now >= rise_ms;
  const bool dead = now >= kKillMs && !risen;
  for (size_t n = 0; n < row.size(); ++n) {
    const Stood& s = row[n];
    if (now < kKillMs || by != Struck::kPieces) {
      cl::RtcwSceneFigure f;
      f.entity = int32_t(n) + 1;
      f.look = int32_t(n) + 1;
      std::copy_n(s.at, 3, f.origin);
      f.angles[1] = yaw + 150;
      f.legs_anim = f.torso_anim = dead ? s.dies : risen ? s.rises : s.rests;
      f.dead = dead;
      f.stands = !dead;
      if (dead) f.flags = gc::kRtcwFlagDead;
      if (hatless && !f.stands) f.flags |= kHatOff;
      if (burns) f.alight = 1;
      scene.figures.push_back(f);
    }
    cl::RtcwSceneHit hit;
    if (apart_ms > 0 && now >= apart_ms && now < apart_ms + 200) {
      hit.entity = int32_t(row.size() * 2 + n) + 1;
      hit.turn = 1;
      hit.body = int32_t(n) + 1;
      hit.kind = cl::RtcwHitKind::kInPieces;
      std::copy_n(s.at, 3, hit.at);
      scene.hits.push_back(hit);
      continue;
    }
    if (now < kKillMs || now >= kKillMs + 200) continue;
    hit.entity = int32_t(row.size() + n) + 1;
    hit.turn = 1;
    hit.body = int32_t(n) + 1;
    std::copy_n(s.at, 3, hit.at);
    // From the eye's left and a little before the body.
    const double from = (double(yaw) + 125) * kRadians;
    hit.way[0] = float(ge::core::libm::cos(from)), hit.way[1] = float(ge::core::libm::sin(from));
    if (by == Struck::kRound) {
      hit.kind = cl::RtcwHitKind::kInBody;
      hit.at[2] += 22;
    } else if (by == Struck::kPieces) {
      hit.kind = cl::RtcwHitKind::kInPieces;
    } else {
      hit.kind = cl::RtcwHitKind::kRocket;
      for (int i = 0; i < 2; ++i) hit.at[i] += hit.way[i] * 30;
      hit.at[2] -= 20, hit.way[0] = hit.way[1] = 0, hit.way[2] = 1;
    }
    scene.hits.push_back(hit);
  }
  return scene;
}

void run(gl::Lab& lab) {
  const std::string root = lab.arg("content"), map_name = lab.arg("map");
  if (root.empty()) {
    lab.note("se-rtcw-deaths: no --content, so no character of the game's dies");
    return;
  }
  const bool multi = map_name.starts_with("mp_");
  const auto release = multi ? gc::RtcwRelease::kMulti : gc::RtcwRelease::kSingle;
  const auto w = uint32_t(lab.arg_num("width")), h = uint32_t(lab.arg_num("height"));
  cl::SearchPath files;
  std::string error;
  if (!shooters_edge::labs::rtcw_lab_files(root, multi, files, error)) {
    lab.fail("se-rtcw-deaths: the packs did not mount: " + error,
             "next: point --content at the folder that holds main/");
    return;
  }
  const std::unique_ptr<cl::LoadedMap> map = cl::load_named_map(files, map_name, error);
  std::vector<lm::View> views;
  if (map) views = lm::starts_of(map->bsp.map, map_name, 1, kStandingEye);
  if (views.empty()) {
    lab.fail("se-rtcw-deaths: no map to stand on: " + map_name + " " + error,
             "next: name a map the packs hold (--map=village1)");
    return;
  }
  lm::View v = views.front();
  std::istringstream spot(lab.arg("spot"));
  if (float x = 0, y = 0, z = 0, yaw = 0; spot >> x >> y >> z >> yaw) {
    v.origin = {x, y, z - kStandingEye};
    v.eye.eye[0] = x, v.eye.eye[1] = y, v.eye.eye[2] = z, v.eye.yaw = yaw;
  }
  v.eye.pitch = float(lab.arg_num("pitch"));
  v.eye.fov_y = float(2 *
                      ge::core::libm::atan(ge::core::libm::tan(v.eye.fov_x * kRadians / 2) *
                                           double(h) / double(w)) /
                      kRadians);

  // The row, each let down to the floor under it.
  ge::bsp::BrushTracer tracer(map->bsp.map);
  std::vector<Stood> row;
  const std::vector<std::string> names = shooters_edge::labs::rtcw_lab_names(lab.arg("figures"));
  const auto look = [&](const std::string& name, std::vector<uint8_t>& store) {
    return gc::content::find_file(files, name, store);
  };
  const float ax = float(ge::core::libm::cos(double(v.eye.yaw) * kRadians));
  const float ay = float(ge::core::libm::sin(double(v.eye.yaw) * kRadians));
  const auto ahead = float(lab.arg_num("ahead"));
  for (size_t n = 0; n < names.size(); ++n) {
    Stood s;
    s.line = names[n].find('/') == std::string::npos ? names[n] + "/default/default" : names[n];
    gc::RtcwFigure figure;
    const size_t one = s.line.find('/'), two = s.line.rfind('/');
    if (!gc::load_rtcw_figure(look, s.line.substr(0, one), s.line.substr(one + 1, two - one - 1),
                              s.line.substr(two + 1), gc::RtcwFigureFallback::kSinglePlayer,
                              release, &figure, &error)) {
      lab.note("no figure " + s.line + ": " + error);
      continue;
    }
    s.rests = clip_of(figure,
                      {"relaxed_idle", "alert_idle", "idle", "combat_idle", "stand", "legs_idle"});
    s.dies = clip_of(figure, {"death_chest", "death_gut", "death", "dead", "both_death"});
    s.rises = clip_of(figure, {"revive"});
    const float aside = (float(n) - float(names.size() - 1) / 2) * kApart;
    s.at[0] = v.origin[0] + ax * ahead + ay * aside;
    s.at[1] = v.origin[1] + ay * ahead - ax * aside;
    s.at[2] = v.origin[2] + 24;
    const float lo[3] = {-14, -14, -24}, hi[3] = {14, 14, 48};
    const float down[3] = {s.at[0], s.at[1], s.at[2] - 400};
    std::copy_n(tracer.trace(s.at, down, lo, hi, gc::kRtcwSolid).end, 3, s.at);
    row.push_back(std::move(s));
  }

  auto device = ge::gpu::create_device({.label = "se-rtcw-deaths", .validation = 1});
  if (!device) {
    lab.note("No GPU adapter on this machine: no pictures (install Mesa's Vulkan drivers).");
    return;
  }
  ge::gpu::Device& d = *device;
  ge::gpu::Target out = ge::gpu::create_target(d, "se-rtcw-deaths.final", w, h);
  Staging how;
  how.by = lab.arg("by") == "blast"    ? Struck::kBlast
           : lab.arg("by") == "pieces" ? Struck::kPieces
                                       : Struck::kRound;
  how.apart_ms = int32_t(lab.arg_num("apart") * 1000);
  const std::string state = lab.arg("state");
  how.burns = state.find("burns") != std::string::npos;
  how.hatless = state.find("hatless") != std::string::npos;
  how.night = state.find("night") != std::string::npos;
  cl::ModelLoad models;
  std::vector<std::string> lines{multi ? "multi" : ""};
  for (const Stood& s : row) lines.push_back(s.line);
  models.figures = lines;
  std::vector<int32_t> moments{kKillMs - 100, kKillMs + 150, kKillMs + 400,
                               int32_t(lab.arg_num("seconds") * 1000)};
  const int32_t rise_ms = how.rise_ms = int32_t(lab.arg_num("rises") * 1000);
  if (rise_ms > 0) moments = {rise_ms - 25, rise_ms, rise_ms + 200, rise_ms + 400, rise_ms + 1500};
  const int32_t jump_ms = int32_t(lab.arg_num("jump") * 1000);
  if (jump_ms > 0) moments = {kKillMs - kStepMs, kKillMs + jump_ms, kKillMs + jump_ms};
  std::vector<gl::Picture> sheet;
  std::vector<std::string> words;
  for (const bool lower : {false, true}) {
    if (!lower && lab.arg_num("beside") == 0) continue;
    const bool fallen = lower || jump_ms > 0;
    shooters_edge::look::Picture picture;
    picture.classic = false;
    ge::console::Console con;
    cl::add_rtcw_map_cvars(con.cvars(), picture.q3fx);
    cl::add_rtcw_blood_cvar(con.cvars(), picture.q3fx);
    cl::add_rtcw_effect_cvars(con.cvars(), cl::rtcw_effects());
    shooters_edge::look::add_picture_cvars(con, picture);
    shooters_edge::menu::add_quality(con);
    con.execute(lab.cvars());
    con.execute(fallen ? "v_ragdoll 1" : "v_ragdoll 0");
    const cl::WorldDrawPtr world =
        cl::create_world_draw(d, files, *map, w, h, wgpu::TextureFormat::RGBA8Unorm, picture, {},
                              error, models, cl::rtcw_adapter());
    if (!world) {
      lab.fail(std::format("se-rtcw-deaths: no world of {}: {}", map_name, error),
               "Read the gpu: lines above. Skill: render.");
      return;
    }
    for (const std::string& who : cl::wait_rtcw_makeups())
      lab.note(std::format("{} has no bones", who));
    cl::FxState blood;
    blood.on = cl::fx_switches(picture);
    blood.models = &cl::world_models(*world);
    size_t shown = 0;
    bool jumped = false;
    for (int32_t now = 0; shown < moments.size(); now += jumped ? 0 : kStepMs) {
      if (jump_ms > 0 && now == kKillMs) jumped = true, now += jump_ms;
      const cl::RtcwScene scene = staged(row, v.eye.yaw, now, how);
      cl::FxFrame fx;
      fx.scene = &scene;
      fx.jumps = jumped && lower ? 1 : 0;
      ge::ui::DrawList overlay;
      overlay.begin(int(w), int(h));
      const ge::render::FrameView view = lm::frame_view(v.eye, double(now) / 1000);
      if (fallen) cl::step_corpses({}, blood, double(now) / 1000, fx);
      cl::draw_world(d, *world, view, fx, nullptr, double(kStepMs) / 1000, overlay, out.view);
      if (now < moments[shown]) continue;
      ++shown;
      ge::gpu::Image img = ge::gpu::read_now(d, out);
      sheet.push_back(gl::Picture{int(img.width), int(img.height), std::move(img.rgba)});
      words.push_back((jump_ms > 0 ? (lower ? "jump told  " : "jump untold  ")
                       : fallen    ? "v_ragdoll 1  "
                                   : "v_ragdoll 0  ") +
                      ge::core::num::to_fixed(double(now - kKillMs) / 1000, 2) + " s");
    }
  }
  const std::string id = lab.arg("id").empty() ? lab.arg("by") : lab.arg("id");
  lab.shot({id,
            "CHARACTERS KILLED",
            lab.arg("figures") + " on " + map_name + ", struck by a " + lab.arg("by") +
                ": the game's own death over the fallen body",
            "bodies bend at their joints, lie on the floor and keep their clothes on",
            {}},
           ge::lab::explosion_scene::sheet_of(sheet, words, int(moments.size())), Det::measured);
}

const gl::LabSpec kSpec{
    "se-rtcw-deaths",
    gl::LabKind::picture,
    "game:shooters_edge",
    "games/shooters_edge/games/rtcw/client/gpu_rtcw_fallen.hpp (the bodies of Return to Castle "
    "Wolfenstein's characters)",
    "shooter",
    "Does each character have bones, and does its body bend, land and lie as a body does?",
    {{"content", "", "the folder that holds the game's main/; empty: nothing is drawn"},
     {"map", "forest", "the map they stand on (mp_*: the multiplayer packs)"},
     {"figures", "infantryss,eliteguard,officerss,mechanic",
      "who stands there, a comma between: a model, or model/skin/head"},
     {"by", "round", "round | blast | pieces: what strikes them"},
     {"spot", "", "the eye instead of the map's start: \"x y z yaw\""},
     {"ahead", "150", "units from the eye to the row"},
     {"pitch", "12", "degrees the eye looks down"},
     {"seconds", "2.6", "the last moment shown"},
     {"rises", "0",
      "seconds from the start until they get up again by their own clip (a zombie, a medic's "
      "patient), shown in five moments; 0: they stay down"},
     {"apart", "0",
      "seconds from the start until the bodies are blown apart as they lie; 0: never"},
     {"jump", "0",
      "seconds after they are struck that a recording's jump lands on, from just before; 0: none"},
     {"state", "", "burns, hatless, night (through the night scope), a comma between"},
     {"beside", "1", "0: the fallen bodies alone"},
     {"id", "", "the shot's name; empty: --by"},
     {"width", "480", "a picture's width"},
     {"height", "300", "a picture's height"},
     {"cvars", "", "console lines, as in the window"}},
    "",
    run,
};
GE_LAB(kSpec);

}  // namespace
