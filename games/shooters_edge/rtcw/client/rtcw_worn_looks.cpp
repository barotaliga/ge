// The looks and sounds of another game's weapons (rtcw_worn_looks.hpp).
//
// ge:summary Rows of the files Quake, Quake II and Quake III Arena keep for each weapon
// ge:keywords rtcw classic-remix worn-looks weapon-files view-frames weapon-rows
// ge:skill classic shooter
// ge:test tests/rtcw_worn_looks_test.cpp
#include "shooters_edge/rtcw/client/rtcw_worn_looks.hpp"

#include <algorithm>
#include <vector>

#include "shooters_edge/profiles/built_games.hpp"
#if SE_BUILT_Q1
#include "shooters_edge/q1/defs/q1_arms.hpp"
#endif
#if SE_BUILT_Q2
#include "shooters_edge/q2/defs/q2_arms.hpp"
#endif
#if SE_BUILT_Q3
#include "shooters_edge/q3/defs/q3_arm_strings.hpp"
#endif

namespace shooters_edge::client {

namespace {

namespace gc = ge::classic;
using Looks = std::vector<RtcwWornLook>;

#if SE_BUILT_Q1 || SE_BUILT_Q2 || SE_BUILT_Q3
constexpr std::array<float, 3> kYellow{1, 1, 0}, kFlame{1, 0.75f, 0}, kPale{0.6f, 0.6f, 1};
constexpr std::array<float, 3> kGreen{0, 1, 0};

std::string sound(std::string_view name) {
  return name.empty() ? std::string() : std::string("sound/").append(name);
}
#endif

#if SE_BUILT_Q1
RtcwWornLook of_quake(gc::Q1ArmId id, std::string_view arm, std::string held, const char* icon) {
  const auto n = static_cast<size_t>(id);
  RtcwWornLook l;
  l.arm = arm;
  l.view = gc::kQ1ArmViews[n];
  l.held = std::move(held);
  if (icon != nullptr) l.icon = std::string("gfx.wad:") + icon;
  l.fire = sound(gc::kQ1ArmFireSounds[n]);
  l.first = gc::kQ1ArmFrames[n].first;
  l.last = gc::kQ1ArmFrames[n].last;
  l.loops = gc::kQ1ArmFrames[n].loops;
  l.light = {1, 0.9f, 0.6f};
  return l;
}

Looks quake() {
  using Id = gc::Q1ArmId;
  Looks all;
  all.push_back(of_quake(Id::axe, "axe", "", nullptr));
  all.back().light = {};
  all.push_back(of_quake(Id::shotgun, "shotgun", "", "inv_shotgun"));
  all.push_back(of_quake(Id::super_shotgun, "super shotgun", "progs/g_shot.mdl", "inv_sshotgun"));
  all.push_back(of_quake(Id::nailgun, "nailgun", "progs/g_nail.mdl", "inv_nailgun"));
  all.back().missile = "progs/spike.mdl";
  all.push_back(of_quake(Id::super_nailgun, "super nailgun", "progs/g_nail2.mdl", "inv_snailgun"));
  all.back().missile = "progs/s_spike.mdl";
  all.push_back(
      of_quake(Id::grenade_launcher, "grenade launcher", "progs/g_rock.mdl", "inv_rlaunch"));
  all.back().missile = "progs/grenade.mdl";
  all.back().smokes = true;
  all.back().bounce = sound(gc::kQ1Bounce);
  all.back().blast = sound(gc::kQ1Blasted);
  all.push_back(
      of_quake(Id::rocket_launcher, "rocket launcher", "progs/g_rock2.mdl", "inv_srlaunch"));
  all.back().missile = "progs/missile.mdl";
  all.back().smokes = true;
  all.back().shines = kFlame;
  all.back().blast = sound(gc::kQ1Blasted);
  all.push_back(of_quake(Id::lightning, "lightning gun", "progs/g_light.mdl", "inv_lightng"));
  RtcwWornLook& arc = all.back();
  constexpr float kMs = 1000;
  arc.again = arc.fire;
  arc.again_ms = static_cast<int32_t>(gc::kQ1BeamSoundEvery * kMs);
  arc.fire = sound(gc::kQ1BeamStart);
  arc.line = RtcwWornLine::kBeam;
  arc.piece = "progs/bolt2.mdl";
  arc.light = kPale;
  return all;
}
#endif

#if SE_BUILT_Q2
// One weapon: its words in the files' names, then what flies from it and what it says.
struct Quake2Row {
  gc::Q2ArmId id;
  RtcwWornLine line = RtcwWornLine::kNone;
  bool smokes = false, hums_held = false;
  std::string_view arm, model, icon, fire;
  std::string_view missile = {}, hum = {}, flight = {}, bounce = {}, blast = {};
  std::array<float, 3> shines = {};
  std::array<float, 3> light = kYellow;
};

constexpr std::string_view kBolt = "models/objects/laser/tris.md2";
constexpr Quake2Row kQuake2Rows[] = {
    {.id = gc::Q2ArmId::blaster,
     .arm = "blaster",
     .model = "blast",
     .icon = "blaster",
     .fire = "weapons/blastf1a.wav",
     .missile = kBolt,
     .shines = kYellow},
    {.id = gc::Q2ArmId::shotgun,
     .arm = "shotgun",
     .model = "shotg",
     .icon = "shotgun",
     .fire = "weapons/shotgf1b.wav"},
    {.id = gc::Q2ArmId::super_shotgun,
     .arm = "super shotgun",
     .model = "shotg2",
     .icon = "sshotgun",
     .fire = "weapons/sshotf1b.wav"},
    {.id = gc::Q2ArmId::machinegun,
     .arm = "machinegun",
     .model = "machn",
     .icon = "machinegun",
     .fire = "weapons/machgf1b.wav"},
    {.id = gc::Q2ArmId::chaingun,
     .arm = "chaingun",
     .model = "chain",
     .icon = "chaingun",
     .fire = "weapons/machgf1b.wav",
     .hum = "weapons/chngnl1a.wav"},
    {.id = gc::Q2ArmId::grenade_launcher,
     .smokes = true,
     .arm = "grenade launcher",
     .model = "launch",
     .icon = "glauncher",
     .fire = "weapons/grenlf1a.wav",
     .missile = "models/objects/grenade/tris.md2",
     .bounce = gc::kQ2GrenadeBounce,
     .blast = gc::kQ2GrenadeBoom},
    {.id = gc::Q2ArmId::rocket_launcher,
     .smokes = true,
     .arm = "rocket launcher",
     .model = "rocket",
     .icon = "rlauncher",
     .fire = "weapons/rocklf1a.wav",
     .missile = "models/objects/rocket/tris.md2",
     .flight = "weapons/rockfly.wav",
     .blast = gc::kQ2RocketBoom,
     .shines = kFlame},
    {.id = gc::Q2ArmId::hyperblaster,
     .arm = "hyperblaster",
     .model = "hyperb",
     .icon = "hyperblaster",
     .fire = "weapons/hyprbf1a.wav",
     .missile = kBolt,
     .hum = "weapons/hyprbl1a.wav",
     .shines = kYellow},
    {.id = gc::Q2ArmId::railgun,
     .line = RtcwWornLine::kRail,
     .hums_held = true,
     .arm = "railgun",
     .model = "rail",
     .icon = "railgun",
     .fire = "weapons/railgf1a.wav",
     .hum = "weapons/rg_hum.wav",
     .light = {0.5f, 0.5f, 1}},
    {.id = gc::Q2ArmId::bfg,
     .arm = "bfg10k",
     .model = "bfg",
     .icon = "bfg",
     .fire = "weapons/bfg__f1y.wav",
     .missile = "sprites/s_bfg1.sp2",
     .flight = "weapons/bfg__l1a.wav",
     .blast = "weapons/bfg__x1b.wav",
     .shines = kGreen,
     .light = kGreen},
};

Looks quake2() {
  Looks all;
  for (const Quake2Row& row : kQuake2Rows) {
    const gc::Q2Arm& own = gc::q2_arm(row.id);
    const std::string file = std::string(row.model).append("/tris.md2");
    RtcwWornLook& l = all.emplace_back();
    l.arm = row.arm;
    l.view = "models/weapons/v_" + file;
    l.held = "models/weapons/g_" + file;
    l.icon = std::string("pics/w_").append(row.icon).append(".pcx");
    l.missile = row.missile;
    l.fire = sound(row.fire);
    l.hum = sound(row.hum);
    l.flight = sound(row.flight);
    l.bounce = sound(row.bounce);
    l.blast = sound(row.blast);
    l.shines = row.shines;
    l.light = row.light;
    l.line = row.line;
    l.smokes = row.smokes;
    l.hums_held = row.hums_held;
    l.glows = l.missile.ends_with(".sp2");
    l.rest = own.frames.last_fire + 1;
    l.loops = own.held != gc::Q2Held::once;
    l.first = l.loops ? own.frames.fire_from : own.frames.last_activate + 1;
    l.last = l.loops ? own.frames.fire_to : own.frames.last_fire;
  }
  return all;
}
#endif

#if SE_BUILT_Q3
RtcwWornLook of_arena(int32_t weapon, std::string_view arm, std::string_view folder,
                      std::string_view icon, std::array<float, 3> light) {
  RtcwWornLook l;
  l.arm = arm;
  l.view = l.held =
      std::string("models/weapons2/").append(folder).append("/").append(folder).append(".md3");
  l.icon = std::string("icons/iconw_").append(icon);
  l.fire = sound(gc::kQ3ArmFireSounds[static_cast<size_t>(weapon)]);
  l.light = light;
  l.parts = true;
  return l;
}

Looks arena() {
  Looks all;
  all.push_back(of_arena(gc::kQ3Gauntlet, "gauntlet", "gauntlet", "gauntlet", {}));
  all.push_back(of_arena(gc::kQ3Machinegun, "machinegun", "machinegun", "machinegun", kYellow));
  all.push_back(of_arena(gc::kQ3Shotgun, "shotgun", "shotgun", "shotgun", kYellow));
  all.push_back(
      of_arena(gc::kQ3GrenadeLauncher, "grenade launcher", "grenadel", "grenade", {1, 0.7f, 0}));
  all.back().missile = "models/ammo/grenade1.md3";
  all.back().smokes = true;
  all.back().bounce = sound(gc::kQ3GrenadeBounce);
  all.back().blast = sound(gc::kQ3BlastSound);
  all.push_back(of_arena(gc::kQ3RocketLauncher, "rocket launcher", "rocketl", "rocket", kFlame));
  all.back().missile = "models/ammo/rocket/rocket.md3";
  all.back().smokes = true;
  all.back().shines = kFlame;
  all.back().flight = sound("weapons/rocket/rockfly.wav");
  all.back().blast = sound(gc::kQ3BlastSound);
  all.push_back(of_arena(gc::kQ3LightningGun, "lightning gun", "lightning", "lightning", kPale));
  all.back().line = RtcwWornLine::kBeam;
  all.back().hum = sound("weapons/lightning/lg_hum.wav");
  all.push_back(of_arena(gc::kQ3Railgun, "railgun", "railgun", "railgun", {1, 0.5f, 0}));
  all.back().line = RtcwWornLine::kRail;
  all.back().hum = sound("weapons/railgun/rg_hum.wav");
  all.back().hums_held = true;
  all.push_back(of_arena(gc::kQ3PlasmaGun, "plasma gun", "plasma", "plasma", kPale));
  all.back().missile = gc::kQ3PlasmaGlow;
  all.back().glows = true;
  all.back().shines = kPale;
  all.back().flight = sound("weapons/plasma/lasfly.wav");
  all.back().blast = sound(gc::kQ3PlasmaHitSound);
  all.push_back(of_arena(gc::kQ3Bfg, "bfg10k", "bfg", "bfg", {1, 0.7f, 1}));
  all.back().missile = "models/weaphits/bfg.md3";
  all.back().shines = {1, 0.7f, 1};
  all.back().hum = sound("weapons/bfg/bfg_hum.wav");
  all.back().hums_held = true;
  all.back().flight = sound("weapons/rocket/rockfly.wav");
  all.back().blast = sound(gc::kQ3BlastSound);
  return all;
}
#endif

struct Game {
  std::string_view id;
  Looks looks;
};
const std::vector<Game>& games() {
  static const std::vector<Game> all{
#if SE_BUILT_Q1
      {"q1", quake()},
#endif
#if SE_BUILT_Q2
      {"q2", quake2()},
#endif
#if SE_BUILT_Q3
      {"q3", arena()},
#endif
  };
  return all;
}

}  // namespace

std::span<const std::string_view> rtcw_worn_games() {
  static const std::vector<std::string_view> ids = [] {
    std::vector<std::string_view> out;
    for (const Game& g : games()) out.push_back(g.id);
    return out;
  }();
  return ids;
}

std::span<const RtcwWornLook> rtcw_worn_looks(std::string_view id) {
  for (const Game& g : games())
    if (g.id == id) return g.looks;
  return {};
}

const RtcwWornLook* rtcw_worn_look(const gc::RtcwWorn* worn, int32_t weapon) {
  const gc::RtcwWornArm* arm = gc::rtcw_worn_arm(worn, weapon);
  if (arm == nullptr) return nullptr;
  const std::span<const RtcwWornLook> looks = rtcw_worn_looks(gc::rtcw_worn_id(*worn));
  const auto at = std::ranges::find(looks, arm->name, &RtcwWornLook::arm);
  return at == looks.end() ? nullptr : &*at;
}

int32_t rtcw_worn_view_frame(const RtcwWornLook& look, int32_t now_ms, int32_t since_ms,
                             bool firing) {
  constexpr int32_t kFrameMs = 100;
  if (look.last <= 0 || since_ms < 0) return look.rest;
  if (look.loops)
    return firing ? look.first + now_ms / kFrameMs % (look.last - look.first + 1) : look.rest;
  const int32_t frame = look.first + since_ms / kFrameMs;
  return frame <= look.last ? frame : look.rest;
}

}  // namespace shooters_edge::client
