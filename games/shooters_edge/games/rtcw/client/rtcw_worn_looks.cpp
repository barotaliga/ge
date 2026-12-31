// The looks and sounds of another game's weapons (rtcw_worn_looks.hpp).
//
// ge:summary Rows of the files Quake, Quake II and Quake III Arena keep for each weapon
// ge:keywords rtcw classic-remix worn-looks weapon-files weapon-rows
// ge:skill classic shooter
// ge:test tests/rtcw_worn_looks_test.cpp
#include "shooters_edge/games/rtcw/client/rtcw_worn_looks.hpp"

#include <algorithm>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "shooters_edge/profiles/built_games.hpp"
#if SE_BUILT_Q1
#include "shooters_edge/games/q1/defs/q1_arms.hpp"
#endif
#if SE_BUILT_Q2
#include "shooters_edge/games/q2/defs/q2_arms.hpp"
#endif
#if SE_BUILT_Q3
#include "shooters_edge/games/q3/defs/q3_arm_strings.hpp"
#endif

namespace shooters_edge::client {

namespace {

namespace gc = ge::classic;
using Looks = std::vector<RtcwWornLook>;

#if SE_BUILT_Q1 || SE_BUILT_Q2 || SE_BUILT_Q3
[[maybe_unused]] constexpr std::array<float, 3> kYellow{1, 1, 0}, kFlame{1, 0.75f, 0},
    kPale{0.6f, 0.6f, 1}, kGreen{0, 1, 0}, kWhite{1, 1, 1};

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
  l.hand = {.game = "q1", .id = static_cast<int>(id)};
  l.light = kWhite;  // Quake's lights have no colour
  return l;
}

// A nail's end: four in five a tink, the rest one of three whines, the last twice as likely.
std::vector<std::string> nail_ends() {
  constexpr size_t kTinks = 16;
  std::vector<std::string> all(kTinks, sound("weapons/tink1.wav"));
  for (const std::string_view whine :
       {"weapons/ric1.wav", "weapons/ric2.wav", "weapons/ric3.wav", "weapons/ric3.wav"})
    all.push_back(sound(whine));
  return all;
}

Looks quake() {
  using Id = gc::Q1ArmId;
  Looks all;
  all.push_back(of_quake(Id::axe, "axe", "", nullptr));
  all.back().light = {};
  all.back().walls = {sound("player/axhit2.wav")};
  all.back().body = sound("player/axhit1.wav");
  // Quake lets none lie about: the double one stands for it.
  all.push_back(of_quake(Id::shotgun, "shotgun", "progs/g_shot.mdl", "inv_shotgun"));
  all.push_back(of_quake(Id::super_shotgun, "super shotgun", "progs/g_shot.mdl", "inv_sshotgun"));
  all.push_back(of_quake(Id::nailgun, "nailgun", "progs/g_nail.mdl", "inv_nailgun"));
  all.back().missile = "progs/spike.mdl";
  all.back().ball = RtcwWornBall::kNail;
  all.back().walls = nail_ends();
  all.push_back(of_quake(Id::super_nailgun, "super nailgun", "progs/g_nail2.mdl", "inv_snailgun"));
  all.back().missile = "progs/s_spike.mdl";
  all.back().ball = RtcwWornBall::kNail;
  all.back().walls = nail_ends();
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
  all.back().shines = kWhite;
  all.back().blast = sound(gc::kQ1Blasted);
  all.push_back(of_quake(Id::lightning, "lightning gun", "progs/g_light.mdl", "inv_lightng"));
  RtcwWornLook& arc = all.back();
  constexpr float kMs = 1000;
  arc.again = arc.fire;
  arc.again_ms = static_cast<int32_t>(gc::kQ1BeamSoundEvery * kMs);
  arc.fire = sound(gc::kQ1BeamStart);
  arc.line = RtcwWornLine::kBeam;
  arc.piece = "progs/bolt2.mdl";
  arc.light = kWhite;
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
     .blast = gc::kQ2GrenadeBoom,
     .light = {1, 0.5f, 0}},
    {.id = gc::Q2ArmId::rocket_launcher,
     .smokes = true,
     .arm = "rocket launcher",
     .model = "rocket",
     .icon = "rlauncher",
     .fire = "weapons/rocklf1a.wav",
     .missile = "models/objects/rocket/tris.md2",
     .flight = "weapons/rockfly.wav",
     .blast = gc::kQ2RocketBoom,
     .shines = kFlame,
     .light = {1, 0.5f, 0.2f}},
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

// A bullet's end: three whines, each once in sixteen; a bolt's always hisses.
std::vector<std::string> quake2_ends(gc::Q2ArmId id) {
  using Id = gc::Q2ArmId;
  if (id == Id::blaster || id == Id::hyperblaster) return {sound("weapons/lashit.wav")};
  if (id != Id::machinegun && id != Id::chaingun) return {};
  constexpr size_t kChances = 16;
  std::vector<std::string> all{sound("world/ric1.wav"), sound("world/ric2.wav"),
                               sound("world/ric3.wav")};
  all.resize(kChances);
  return all;
}

// The shot and the action worked after it.
std::vector<RtcwWornSample> quake2_shots(gc::Q2ArmId id) {
  constexpr int kRoundsAtOnce = 3;  // the chaingun's in a tenth of a second
  gc::Q2ArmSound told[3];
  const int count = gc::q2_arm_shot_sounds(id, kRoundsAtOnce, told);
  std::vector<RtcwWornSample> all;
  for (const gc::Q2ArmSound& one : std::span(told).first(static_cast<size_t>(count))) {
    std::string file = sound(one.name);
    if (const size_t at = file.find("%d"); at != std::string::npos) file.replace(at, 2, "#");
    all.push_back({std::move(file), one.variants, one.delay});
  }
  return all;
}

Looks quake2() {
  Looks all;
  for (const Quake2Row& row : kQuake2Rows) {
    const std::string file = std::string(row.model).append("/tris.md2");
    RtcwWornLook& l = all.emplace_back();
    l.arm = row.arm;
    l.view = "models/weapons/v_" + file;
    l.held = "models/weapons/g_" + file;
    l.icon = std::string("pics/w_").append(row.icon).append(".pcx");
    l.missile = row.missile;
    if (row.missile == kBolt) l.ball = RtcwWornBall::kBolt;
    if (row.id == gc::Q2ArmId::bfg) l.ball = RtcwWornBall::kCannon;
    l.fire = sound(row.fire);
    l.hum = sound(row.hum);
    l.flight = sound(row.flight);
    l.bounce = sound(row.bounce);
    l.blast = sound(row.blast);
    l.shots = quake2_shots(row.id);
    l.walls = quake2_ends(row.id);
    if (row.id == gc::Q2ArmId::chaingun) {
      l.starts = sound("weapons/chngnu1a.wav");
      l.stops = sound("weapons/chngnd1a.wav");
    }
    if (row.id == gc::Q2ArmId::hyperblaster) l.stops = sound("weapons/hyprbd1a.wav");
    l.empty = sound("weapons/noammo.wav");
    l.shines = row.shines;
    l.light = row.light;
    l.line = row.line;
    l.smokes = row.smokes;
    l.hums_held = row.hums_held;
    l.glows = l.missile.ends_with(".sp2");
    l.hand = {.game = "q2", .id = static_cast<int>(row.id)};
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
  l.reach = 300;
  l.empty = sound(gc::kQ3NoAmmoSound);
  l.parts = true;
  l.hand = {.game = "q3", .id = weapon};
  return l;
}

Looks arena() {
  Looks all;
  all.push_back(of_arena(gc::kQ3Gauntlet, "gauntlet", "gauntlet", "gauntlet", kPale));
  all.back().steady = true;
  // It is heard running, and strikes only into a body.
  all.back().body = std::exchange(all.back().fire, {});
  all.back().hum = sound("weapons/melee/fstrun.wav");
  all.push_back(of_arena(gc::kQ3Machinegun, "machinegun", "machinegun", "machinegun", kYellow));
  constexpr int32_t kShotKinds = 4;
  all.back().shots = {{sound("weapons/machinegun/machgf#b.wav"), kShotKinds}};
  all.back().walls = {sound("weapons/machinegun/ric1.wav"), sound("weapons/machinegun/ric2.wav"),
                      sound("weapons/machinegun/ric3.wav"), sound("weapons/machinegun/ric3.wav")};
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
  all.back().rest_hum = sound("weapons/melee/fsthum.wav");
  all.back().walls = {sound("weapons/lightning/lg_hit.wav"), sound("weapons/lightning/lg_hit2.wav"),
                      sound("weapons/lightning/lg_hit2.wav"),
                      sound("weapons/lightning/lg_hit3.wav")};
  all.push_back(of_arena(gc::kQ3Railgun, "railgun", "railgun", "railgun", {1, 0.5f, 0}));
  all.back().line = RtcwWornLine::kRail;
  all.back().hum = sound("weapons/railgun/rg_hum.wav");
  all.back().walls = {sound(gc::kQ3PlasmaHitSound)};
  all.back().hums_held = true;
  all.push_back(of_arena(gc::kQ3PlasmaGun, "plasma gun", "plasma", "plasma", kPale));
  all.back().missile = gc::kQ3PlasmaGlow;
  all.back().ball = RtcwWornBall::kPlasma;
  all.back().glows = true;
  all.back().shines = kPale;
  all.back().flight = sound("weapons/plasma/lasfly.wav");
  all.back().walls = {sound(gc::kQ3PlasmaHitSound)};
  all.push_back(of_arena(gc::kQ3Bfg, "bfg10k", "bfg", "bfg", {1, 0.7f, 1}));
  all.back().missile = "models/weaphits/bfg.md3";
  all.back().ball = RtcwWornBall::kGreatPlasma;
  all.back().shines = {1, 0.7f, 1};
  all.back().hum = sound("weapons/bfg/bfg_hum.wav");
  all.back().hums_held = true;
  all.back().flight = sound("weapons/rocket/rockfly.wav");
  all.back().walls = {sound(gc::kQ3BlastSound)};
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

constexpr std::string_view kGuestMark = "worn:";

std::string rtcw_guest_sound(std::string_view file) {
  constexpr std::string_view kFolder = "sound/";
  if (file.starts_with(kFolder)) file.remove_prefix(kFolder.size());
  return file.empty() ? std::string() : std::string(kGuestMark).append(file);
}

std::string_view rtcw_guest_sound_file(std::string_view told) {
  return told.starts_with(kGuestMark) ? told.substr(kGuestMark.size()) : std::string_view();
}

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

}  // namespace shooters_edge::client
