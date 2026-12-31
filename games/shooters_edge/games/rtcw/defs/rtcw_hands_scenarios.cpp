// The weapon step's recorded scenarios (rtcw_hands_scenarios.hpp): a player state loaded with
// every weapon, scripts of commands over it, the recording's lines and hash.
//
// ge:summary Return to Castle Wolfenstein's weapon step's scenarios: states, scripts, the lines
// ge:keywords rtcw hands weapon-step scenarios recording random-commands
// ge:skill classic shooter testing
// ge:test tests/rtcw_hands_test.cpp
#include "shooters_edge/games/rtcw/defs/rtcw_hands_scenarios.hpp"

#include <cstddef>
#include <cstdio>
#include <cstring>

#include "core/prng.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"

namespace ge::classic {

namespace {

// The values the scenarios set that the hands read apart from the weapon's own.
constexpr int32_t kEfCrouching = 32, kEfMelee = 2048, kEfZooming = 0x400000;
constexpr int kPersTeam = 3, kTeamSpectator = 3, kPersMountedGun = 14;
constexpr int32_t kAiSoldier = 1, kAiZombie = 3, kAiLoper = 6, kAiSuperSoldier = 11,
                  kAiProtoSoldier = 13;
constexpr int32_t kGameWolf = 5;

uint64_t fold(uint64_t h, const void* data, size_t n) {
  const auto* p = static_cast<const uint8_t*>(data);
  for (size_t i = 0; i < n; ++i) {
    h ^= p[i];
    h *= 0x100000001b3ull;
  }
  return h;
}

uint32_t bits(float f) {
  uint32_t u;
  std::memcpy(&u, &f, 4);
  return u;
}

uint32_t name_seed(const char* name) {
  uint32_t h = 2166136261u;
  for (const char* p = name; *p; ++p) h = (h ^ static_cast<uint8_t>(*p)) * 16777619u;
  return h;
}

int32_t roll(void* ctx) { return core::int_in(*static_cast<core::Rng*>(ctx), 0, 0x7fff); }

// A player standing still at time 1000 who carries every weapon a player can, each loaded with
// part of a clip and a reserve, the knife and pistol's ammunition, three grenades of each kind,
// one of every holdable item, and the mp40 ready in the hands.
RtcwPlayerState armed_state() {
  RtcwPlayerState ps{};
  ps.command_time = 1000;
  ps.ground_entity = kRtcwEntityWorld;
  ps.stats[kRtcwStatHealth] = 100;
  ps.stats[kRtcwStatMaxHealth] = 100;
  for (int32_t w = kRtcwWeaponKnife; w <= kRtcwWeaponDynamite; ++w) {
    ps.weapons[w >> 5] |= 1 << (w & 31);
    ps.ammo[w] = 60;
    ps.ammo_clip[w] = 12;
  }
  ps.ammo[kRtcwWeaponGrenadeLauncher] = ps.ammo_clip[kRtcwWeaponGrenadeLauncher] = 3;
  ps.ammo[kRtcwWeaponGrenadePineapple] = ps.ammo_clip[kRtcwWeaponGrenadePineapple] = 3;
  ps.ammo[kRtcwWeaponDynamite] = ps.ammo_clip[kRtcwWeaponDynamite] = 2;
  ps.ammo[kRtcwWeaponVenom] = ps.ammo_clip[kRtcwWeaponVenom] = 200;
  ps.ammo[kRtcwWeaponFlamethrower] = ps.ammo_clip[kRtcwWeaponFlamethrower] = 200;
  ps.ammo[kRtcwWeaponTesla] = ps.ammo_clip[kRtcwWeaponTesla] = 200;
  for (int i = 1; i < kRtcwListEntries; ++i) ps.holdable[i] = 1;
  ps.weapon = kRtcwWeaponMp40;
  ps.view_height = 40;
  return ps;
}

// One scenario under way.
struct Rec {
  RtcwHandsStepper stepper{};
  int every = 4;
  std::vector<std::string>* out = nullptr;
  RtcwPlayerState (*arm)() = armed_state;  // the state each scenario starts from
  RtcwMoveRules base{};                    // the rules each scenario starts with

  const char* name = "";
  RtcwMoveRules rules{};
  RtcwPlayerState ps{};
  RtcwMoveKeep keep{};
  RtcwCommand last{};
  core::Rng dice{1};
  int frame = 0;
  int32_t time = 0;
  uint64_t hash = 0;
  int32_t water = 0;
  bool no_clips = false;
  bool auto_reload = false;
  bool lined = false;

  void begin(const char* scenario) {
    name = scenario;
    rules = base;
    ps = arm();
    keep = {};
    last = {};
    last.server_time = ps.command_time;
    last.weapon = static_cast<uint8_t>(ps.weapon);
    dice = core::make_rng(name_seed(scenario));
    frame = 0;
    time = ps.command_time;
    hash = 0xcbf29ce484222325ull;
    water = 0;
    no_clips = false;
    auto_reload = false;
  }

  void line() {
    const int w = ps.weapon & 63;
    char buf[400];
    std::snprintf(
        buf, sizeof buf, "%s %04x %016llx %x %x %x %x %x %x %x %x %x %x %x %x %x %x %x %x %x %08x",
        name, static_cast<unsigned>(frame), static_cast<unsigned long long>(hash),
        static_cast<unsigned>(ps.weapon), static_cast<unsigned>(ps.weapon_state),
        static_cast<unsigned>(ps.weapon_time), static_cast<unsigned>(ps.weapon_delay),
        static_cast<unsigned>(ps.grenade_time_left), static_cast<unsigned>(ps.ammo_clip[w]),
        static_cast<unsigned>(ps.ammo[w]), static_cast<unsigned>(ps.weapon_heat),
        static_cast<unsigned>(ps.aim_spread), static_cast<unsigned>(ps.weapon_anim),
        static_cast<unsigned>(ps.event_sequence), static_cast<unsigned>(ps.events[0]),
        static_cast<unsigned>(ps.events[1]), static_cast<unsigned>(ps.events[2]),
        static_cast<unsigned>(ps.events[3]), static_cast<unsigned>(ps.entity_flags),
        static_cast<unsigned>(keep.venom_time), bits(keep.aim_spread_float));
    out->emplace_back(buf);
    lined = true;
  }

  // One command `msec` after the last.
  void step(int msec, RtcwCommand c) {
    time += msec;
    c.server_time = time;
    RtcwMove m{};
    m.cmd = c;
    m.old_cmd = last;
    m.no_weapon_clips = no_clips;
    m.auto_reload = auto_reload;
    m.dice = {&dice, roll};
    int32_t ms = c.server_time - ps.command_time;
    ms = ms < 1 ? 1 : ms > 200 ? 200 : ms;
    stepper.step(stepper.ctx, ps, keep, m, rules, ms, water);
    stepper.spread(stepper.ctx, ps, keep, m, rules);
    ps.command_time = c.server_time;
    last = c;
    hash = fold(hash, &ps, sizeof ps);
    hash = fold(hash, &keep, offsetof(RtcwMoveKeep, run_frame));
    lined = false;
    if (frame % every == 0) line();
    ++frame;
  }

  void run(int n, int msec, const RtcwCommand& c) {
    for (int i = 0; i < n; ++i) step(msec, c);
  }

  void end() {
    if (!lined) line();
  }
};

RtcwCommand cmd(int32_t weapon, int buttons = 0, int weapon_buttons = 0, float yaw = 0,
                float pitch = 0, int holdable = 0) {
  RtcwCommand c{};
  c.weapon = static_cast<uint8_t>(weapon);
  c.buttons = static_cast<uint8_t>(buttons);
  c.weapon_buttons = static_cast<uint8_t>(weapon_buttons);
  c.angles[0] = rtcw_angle_to_short(pitch);
  c.angles[1] = rtcw_angle_to_short(yaw);
  c.holdable = static_cast<uint8_t>(holdable);
  return c;
}

constexpr int kFire = kRtcwButtonAttack;

// Every weapon raised from the mp40, fired held, tapped, reloaded, fired dry and changed away.
void each_weapon(Rec& r) {
  static const char* const kNames[] = {"none",        "knife",   "luger",     "mp40",   "mauser",
                                       "fg42",        "grenade", "panzer",    "venom",  "flamer",
                                       "tesla",       "colt",    "thompson",  "garand", "pineapple",
                                       "sniperrifle", "snooper", "fg42scope", "sten",   "silencer",
                                       "akimbo",      "special", "dynamite"};
  for (int32_t w = kRtcwWeaponKnife; w <= kRtcwWeaponDynamite; ++w) {
    r.begin(kNames[w]);
    r.run(40, 16, cmd(w));
    r.run(90, 16, cmd(w, kFire));
    r.run(20, 16, cmd(w));
    for (int i = 0; i < 6; ++i) {
      r.run(2, 16, cmd(w, kFire));
      r.run(10, 33, cmd(w));
    }
    r.run(120, 16, cmd(w, 0, kRtcwWeaponReload));
    r.ps.ammo[w] = 0;
    r.run(80, 16, cmd(w, kFire));
    r.run(20, 50, cmd(w));
    r.run(40, 16, cmd(kRtcwWeaponMp40));
    r.end();
  }
}

void special_cases(Rec& r) {
  // Two pistols: one dry while the other fires; both empty and reloaded from the reserve.
  r.begin("akimbo_dry");
  r.ps.ammo_clip[kRtcwWeaponColt] = 1;
  r.ps.ammo_clip[kRtcwWeaponAkimbo] = 4;
  r.run(40, 16, cmd(kRtcwWeaponAkimbo));
  for (int i = 0; i < 12; ++i) {
    r.run(2, 16, cmd(kRtcwWeaponAkimbo, kFire));
    r.run(8, 16, cmd(kRtcwWeaponAkimbo));
  }
  r.run(150, 16, cmd(kRtcwWeaponAkimbo, 0, kRtcwWeaponReload));
  r.end();

  // Grenades held on the fuse until they go, in the campaign and in a team game.
  for (const int32_t g : {int32_t{kRtcwGameSingle}, kGameWolf}) {
    for (const int32_t w :
         {kRtcwWeaponGrenadeLauncher, kRtcwWeaponGrenadePineapple, kRtcwWeaponDynamite}) {
      r.begin(g == kGameWolf ? (w == kRtcwWeaponDynamite ? "dynamite_team" : "grenade_team")
                             : (w == kRtcwWeaponDynamite ? "dynamite_held" : "grenade_held"));
      r.rules.game_type = g;
      r.run(60, 16, cmd(w));
      r.run(40, 16, cmd(w, kFire));
      r.run(60, 16, cmd(w));
      r.run(700, 16, cmd(w, kFire));
      r.run(60, 16, cmd(w));
      r.end();
    }
  }

  // Under water, leaning and zoomed: each weapon's trigger refused or not.
  for (const int32_t w : {kRtcwWeaponMp40, kRtcwWeaponFlamethrower, kRtcwWeaponKnife,
                          kRtcwWeaponTesla, kRtcwWeaponPanzerfaust, kRtcwWeaponVenom}) {
    r.begin("underwater");
    r.water = 3;
    r.run(40, 16, cmd(w));
    r.run(60, 16, cmd(w, kFire));
    r.water = 2;
    r.run(30, 16, cmd(w, kFire));
    r.end();
  }
  for (const int32_t w : {kRtcwWeaponMp40, kRtcwWeaponMauser, kRtcwWeaponGrenadeLauncher}) {
    r.begin("leaning");
    r.run(40, 16, cmd(w));
    r.ps.lean = 12.5f;
    r.run(40, 16, cmd(w, kFire));
    r.ps.lean = 0;
    r.run(40, 16, cmd(w, kFire));
    r.end();
  }
  for (const int32_t w :
       {kRtcwWeaponSniperrifle, kRtcwWeaponSnooperscope, kRtcwWeaponFg42scope, kRtcwWeaponMp40}) {
    r.begin("zoomed");
    r.run(60, 16, cmd(w));
    r.ps.entity_flags |= kEfZooming;
    r.run(30, 16, cmd(w, kFire, kRtcwWeaponZoom, 30, 5));
    r.ps.entity_flags &= ~kEfZooming;
    r.run(30, 16, cmd(w, kFire));
    r.ps.entity_flags |= kEfCrouching;
    r.run(30, 16, cmd(w, kFire, 0, 60));
    r.end();
  }

  // The rotary gun spun up, held until it overheats, let cool, fired again; then a gap.
  r.begin("venom_heat");
  r.run(40, 16, cmd(kRtcwWeaponVenom));
  r.run(600, 16, cmd(kRtcwWeaponVenom, kFire));
  r.run(150, 16, cmd(kRtcwWeaponVenom));
  r.run(200, 16, cmd(kRtcwWeaponVenom, kFire));
  r.run(4, 16, cmd(kRtcwWeaponVenom));
  r.run(40, 16, cmd(kRtcwWeaponVenom, kFire));
  r.end();

  // The holdable items, each pressed once and held.
  r.begin("holdables");
  for (int h = 0; h < kRtcwListEntries; ++h) {
    r.run(3, 16, cmd(kRtcwWeaponMp40, kRtcwButtonUseHoldable, 0, 0, 0, h));
    r.run(3, 16, cmd(kRtcwWeaponMp40));
  }
  r.end();

  // Without clips: every shot from the reserve.
  r.begin("no_clips");
  r.no_clips = true;
  for (const int32_t w :
       {kRtcwWeaponMp40, kRtcwWeaponLuger, kRtcwWeaponAkimbo, kRtcwWeaponMauser}) {
    r.run(40, 16, cmd(w));
    r.run(120, 16, cmd(w, kFire));
    r.run(40, 16, cmd(w, 0, kRtcwWeaponReload));
  }
  r.end();

  // The cast's own weapons in the hands of each character.
  for (const int32_t ai : {kAiSoldier, kAiZombie, kAiLoper, kAiSuperSoldier, kAiProtoSoldier}) {
    r.begin("cast");
    r.ps.ai_character = ai;
    for (const int32_t w : {kRtcwWeaponMonsterAttack1, kRtcwWeaponMonsterAttack2,
                            kRtcwWeaponMonsterAttack3, kRtcwWeaponGauntlet, kRtcwWeaponVenom,
                            kRtcwWeaponFlamethrower, kRtcwWeaponTesla, kRtcwWeaponKnife}) {
      r.ps.weapons[w >> 5] |= 1 << (w & 31);
      r.ps.weapon = w;
      r.ps.weapon_state = kRtcwSpHandsReady;
      r.run(60, 16, cmd(w, kFire));
      r.ps.entity_flags ^= kEfMelee;
      r.run(20, 16, cmd(w));
    }
    r.end();
  }

  // Hands that do nothing (or empty): newly spawned, a spectator, dead, at a mounted gun.
  r.begin("idle_hands");
  r.ps.move_flags |= kRtcwFlagRespawned;
  r.run(20, 16, cmd(kRtcwWeaponLuger, kFire));
  r.ps.move_flags = 0;
  r.ps.persistant[kPersTeam] = kTeamSpectator;
  r.run(20, 16, cmd(kRtcwWeaponLuger, kFire));
  r.ps.persistant[kPersTeam] = 0;
  r.ps.persistant[kPersMountedGun] = 1;
  r.run(20, 16, cmd(kRtcwWeaponLuger, kFire));
  r.ps.persistant[kPersMountedGun] = 0;
  r.run(40, 16, cmd(kRtcwWeaponLuger, kFire));
  r.ps.stats[kRtcwStatHealth] = 0;
  r.ps.move_type = kRtcwMoveDead;
  r.run(20, 16, cmd(kRtcwWeaponLuger, kFire));
  r.end();

  // The level's load hold: no weapon goes off.
  r.begin("reloading_rule");
  r.rules.reloading = true;
  r.run(60, 16, cmd(kRtcwWeaponMp40, kFire));
  r.run(60, 16, cmd(kRtcwWeaponGrenadePineapple, kFire));
  r.end();

  // The aim's spread: turning, running, scoped and not, with haste.
  r.begin("spread");
  for (const int32_t w : {kRtcwWeaponMp40, kRtcwWeaponSniperrifle, kRtcwWeaponMauser,
                          kRtcwWeaponFg42scope, kRtcwWeaponColt}) {
    r.run(40, 16, cmd(w));
    for (int i = 0; i < 60; ++i)
      r.step(16, cmd(w, i % 7 == 0 ? kFire : 0, 0, static_cast<float>(i) * 3.5f,
                     static_cast<float>(i) * 0.7f));
    r.ps.velocity[0] = 260;
    r.ps.velocity[1] = -90;
    r.run(40, 16, cmd(w, 0, 0, 0, 0));
    r.ps.velocity[0] = r.ps.velocity[1] = 0;
    r.ps.ground_entity = kRtcwEntityNone;
    r.run(10, 16, cmd(w));
    r.ps.ground_entity = kRtcwEntityWorld;
    r.run(80, 16, cmd(w));
  }
  r.ps.powerups[kRtcwPowerHaste] = 1;
  r.run(120, 16, cmd(kRtcwWeaponMp40, kFire));
  r.end();
}

// Seeded random commands: buttons, weapons, reloads, items, turns and frame times, with the
// state stirred now and then (water, lean, zoom, an emptied reserve).
void random_hands(Rec& r, const char* name, int commands) {
  r.begin(name);
  core::Rng g = core::make_rng(name_seed(name) ^ 0x5a5a5a5au);
  RtcwCommand c = cmd(kRtcwWeaponMp40);
  float yaw = 0, pitch = 0;
  for (int i = 0; i < commands; ++i) {
    const int32_t pick = core::int_in(g, 0, 99);
    if (pick < 6) c.weapon = static_cast<uint8_t>(core::int_in(g, 0, kRtcwWeaponDynamite + 2));
    if (pick >= 6 && pick < 30) c.buttons ^= kFire;
    if (pick >= 30 && pick < 34) c.weapon_buttons ^= kRtcwWeaponReload;
    if (pick >= 34 && pick < 36) c.holdable = static_cast<uint8_t>(core::int_in(g, 0, 12));
    if (pick >= 36 && pick < 38) c.holdable = 0;
    if (pick >= 38 && pick < 40) c.buttons ^= kRtcwButtonUseHoldable;
    if (pick == 40) r.water = core::int_in(g, 0, 3);
    if (pick == 41) r.ps.lean = r.ps.lean == 0 ? 8.0f : 0.0f;
    if (pick == 42) r.ps.entity_flags ^= kEfZooming;
    if (pick == 43) r.ps.ammo[r.ps.weapon & 31] = 0;
    if (pick == 44) r.ps.ammo[r.ps.weapon & 31] = 40;
    if (pick == 45)
      r.rules.game_type = r.rules.game_type == kGameWolf ? kRtcwGameSingle : kGameWolf;
    yaw += static_cast<float>(core::int_in(g, -40, 40)) * 0.25f;
    pitch = static_cast<float>(core::int_in(g, -60, 60)) * 0.5f;
    c.angles[0] = rtcw_angle_to_short(pitch);
    c.angles[1] = rtcw_angle_to_short(yaw);
    const int msec = pick < 90 ? 16 : core::int_in(g, 1, 260);
    r.step(msec, c);
  }
  r.end();
}

// MULTIPLAYER. A team player standing still at time 1000 who carries every weapon of the list,
// each loaded like single player's, the class weapons long charged, and the mp40 in the hands.
constexpr int kMpPersMountedGun = 12;
constexpr int32_t kMpAiZombie = 3, kMpAiLoper = 8, kMpAiSeaLoper = 9, kMpAiProtoSoldier = 16;
constexpr int32_t kClassSoldier = 0, kClassMedic = 1, kClassEngineer = 2, kClassLieutenant = 3;

int32_t& mp_reserve(RtcwPlayerState& ps, int32_t w) { return ps.ammo[rtcw_mp_weapon(w).ammo_of]; }

RtcwPlayerState armed_state_mp() {
  RtcwPlayerState ps{};
  ps.command_time = 1000;
  ps.ground_entity = kRtcwEntityWorld;
  ps.stats[kRtcwStatHealth] = 100;
  ps.stats[kRtcwStatMaxHealth] = 100;
  ps.persistant[kPersTeam] = 1;
  ps.class_weapon_time = -100000;
  for (int32_t w = kRtcwMpWeaponKnife; w < kRtcwMpWeaponCount; ++w) {
    ps.weapons[w >> 5] |= 1 << (w & 31);
    ps.ammo[w] = 60;
    ps.ammo_clip[w] = 12;
  }
  for (const int32_t w : {kRtcwMpWeaponGrenadeLauncher, kRtcwMpWeaponGrenadePineapple,
                          kRtcwMpWeaponDynamite, kRtcwMpWeaponDynamite2})
    ps.ammo[w] = ps.ammo_clip[w] = 2;
  for (const int32_t w : {kRtcwMpWeaponVenom, kRtcwMpWeaponFlamethrower, kRtcwMpWeaponTesla})
    ps.ammo[w] = ps.ammo_clip[w] = 200;
  for (int i = 1; i < kRtcwListEntries; ++i) ps.holdable[i] = 1;
  ps.weapon = kRtcwMpWeaponMp40;
  ps.view_height = 40;
  return ps;
}

RtcwMoveRules team_rules() {
  RtcwMoveRules rules{};
  rules.release = RtcwRelease::kMulti;
  rules.game_type = kGameWolf;
  rules.soldier_charge_ms = 20000;
  rules.engineer_charge_ms = 30000;
  rules.medic_charge_ms = 45000;
  rules.lieutenant_charge_ms = 40000;
  return rules;
}

// Every weapon raised from the mp40, fired held, tapped, reloaded, fired dry and changed away;
// the five weapons that reload by choice run again with the player's automatic reload on.
void each_weapon_mp(Rec& r) {
  static const char* const kNames[kRtcwMpWeaponCount] = {
      "none",      "knife",       "luger",     "mp40",       "mauser",    "fg42",      "grenade",
      "panzer",    "venom",       "flamer",    "tesla",      "speargun",  "knife2",    "colt",
      "thompson",  "garand",      "bar",       "pineapple",  "rocket",    "sniper",    "snooper",
      "venomfull", "speargunco2", "fg42scope", "bar2",       "sten",      "syringe",   "ammo",
      "arty",      "silencer",    "akimbo",    "cross",      "dynamite",  "dynamite2", "prox",
      "monster1",  "monster2",    "monster3",  "smoketrail", "gauntlet",  "sniperai",  "mortar",
      "bigboom",   "medkit",      "pliers",    "smoke",      "binoculars"};
  const auto one = [&r](int32_t w, bool by_itself) {
    r.begin(kNames[w]);
    r.auto_reload = by_itself;
    r.run(40, 16, cmd(w));
    r.run(90, 16, cmd(w, kFire));
    r.run(20, 16, cmd(w));
    for (int i = 0; i < 6; ++i) {
      r.run(2, 16, cmd(w, kFire));
      r.run(10, 33, cmd(w));
    }
    r.run(120, 16, cmd(w, 0, kRtcwWeaponReload));
    mp_reserve(r.ps, w) = 0;
    r.run(80, 16, cmd(w, kFire));
    r.run(20, 50, cmd(w));
    r.run(40, 16, cmd(kRtcwMpWeaponMp40));
    r.end();
  };
  for (int32_t w = kRtcwMpWeaponKnife; w < kRtcwMpWeaponCount; ++w) one(w, false);
  for (const int32_t w : {kRtcwMpWeaponLuger, kRtcwMpWeaponColt, kRtcwMpWeaponMp40,
                          kRtcwMpWeaponThompson, kRtcwMpWeaponSten, kRtcwMpWeaponAkimbo})
    one(w, true);
}

void special_cases_mp(Rec& r) {
  // Two pistols: one dry while the other fires, then reloaded, by hand and by themselves.
  for (const bool by_itself : {false, true}) {
    r.begin("akimbo_dry");
    r.auto_reload = by_itself;
    r.ps.ammo_clip[kRtcwMpWeaponColt] = 1;
    r.ps.ammo_clip[kRtcwMpWeaponAkimbo] = 4;
    r.run(40, 16, cmd(kRtcwMpWeaponAkimbo));
    for (int i = 0; i < 12; ++i) {
      r.run(2, 16, cmd(kRtcwMpWeaponAkimbo, kFire));
      r.run(8, 16, cmd(kRtcwMpWeaponAkimbo));
    }
    r.run(150, 16, cmd(kRtcwMpWeaponAkimbo, 0, kRtcwWeaponReload));
    r.end();
  }

  // Grenades and dynamite held on the fuse, in the campaign's game type and a team game.
  for (const int32_t g : {int32_t{kRtcwGameSingle}, kGameWolf}) {
    for (const int32_t w : {kRtcwMpWeaponGrenadeLauncher, kRtcwMpWeaponGrenadePineapple,
                            kRtcwMpWeaponDynamite, kRtcwMpWeaponDynamite2}) {
      r.begin(g == kGameWolf ? "fuse_team" : "fuse_single");
      r.rules.game_type = g;
      r.run(60, 16, cmd(w));
      r.run(40, 16, cmd(w, kFire));
      r.run(60, 16, cmd(w));
      r.run(700, 16, cmd(w, kFire));
      r.run(60, 16, cmd(w));
      r.end();
    }
  }

  for (const int32_t w : {kRtcwMpWeaponMp40, kRtcwMpWeaponFlamethrower, kRtcwMpWeaponKnife2,
                          kRtcwMpWeaponDynamite2, kRtcwMpWeaponPanzerfaust, kRtcwMpWeaponVenom}) {
    r.begin("underwater");
    r.water = 3;
    r.run(40, 16, cmd(w));
    r.run(60, 16, cmd(w, kFire));
    r.water = 2;
    r.run(30, 16, cmd(w, kFire));
    r.end();
  }
  // Leaning: no shot (but a grenade), and no reload, asked or by itself.
  for (const int32_t w : {kRtcwMpWeaponMp40, kRtcwMpWeaponMauser, kRtcwMpWeaponGrenadeLauncher,
                          kRtcwMpWeaponDynamite}) {
    r.begin("leaning");
    r.run(40, 16, cmd(w));
    r.ps.lean = 12.5f;
    r.run(40, 16, cmd(w, kFire));
    r.run(40, 16, cmd(w, 0, kRtcwWeaponReload));
    r.ps.ammo_clip[rtcw_mp_weapon(w).clip_of] = 0;
    r.run(40, 16, cmd(w, kFire));
    r.ps.lean = 0;
    r.run(60, 16, cmd(w, kFire));
    r.end();
  }
  // Zoomed: the binoculars' marker in a team game, nothing in the campaign's game type.
  for (const int32_t g : {int32_t{kRtcwGameSingle}, kGameWolf}) {
    for (const int32_t w : {kRtcwMpWeaponSniperrifle, kRtcwMpWeaponSnooperscope,
                            kRtcwMpWeaponFg42scope, kRtcwMpWeaponBinoculars}) {
      r.begin("zoomed");
      r.rules.game_type = g;
      r.run(60, 16, cmd(w));
      r.ps.entity_flags |= kEfZooming;
      r.run(30, 16, cmd(w, kFire, kRtcwWeaponZoom, 30, 5));
      r.ps.entity_flags &= ~kEfZooming;
      r.run(30, 16, cmd(w, kFire));
      r.ps.entity_flags |= kEfCrouching;
      r.run(30, 16, cmd(w, kFire, 0, 60));
      r.end();
    }
  }

  // The guns that heat: held until they overheat, let cool, fired again.
  for (const int32_t w : {kRtcwMpWeaponVenom, kRtcwMpWeaponSten}) {
    r.begin("heat");
    r.run(40, 16, cmd(w));
    r.run(600, 16, cmd(w, kFire));
    r.run(150, 16, cmd(w));
    r.run(200, 16, cmd(w, kFire));
    r.run(4, 16, cmd(w));
    r.run(40, 16, cmd(w, kFire));
    r.end();
  }

  r.begin("holdables");
  for (int h = 0; h < kRtcwListEntries; ++h) {
    r.run(3, 16, cmd(kRtcwMpWeaponMp40, kRtcwButtonUseHoldable, 0, 0, 0, h));
    r.run(3, 16, cmd(kRtcwMpWeaponMp40));
  }
  r.end();

  r.begin("no_clips");
  r.no_clips = true;
  for (const int32_t w :
       {kRtcwMpWeaponMp40, kRtcwMpWeaponLuger, kRtcwMpWeaponAkimbo, kRtcwMpWeaponMauser}) {
    r.run(40, 16, cmd(w));
    r.run(120, 16, cmd(w, kFire));
    r.run(40, 16, cmd(w, 0, kRtcwWeaponReload));
  }
  r.end();

  for (const int32_t ai : {kAiSoldier, kMpAiZombie, kMpAiLoper, kMpAiSeaLoper, kMpAiProtoSoldier}) {
    r.begin("cast");
    r.ps.ai_character = ai;
    for (const int32_t w : {kRtcwMpWeaponMonsterAttack1, kRtcwMpWeaponMonsterAttack2,
                            kRtcwMpWeaponGauntlet, kRtcwMpWeaponVenom, kRtcwMpWeaponTesla,
                            kRtcwMpWeaponKnife, kRtcwMpWeaponGrenadeLauncher}) {
      r.ps.weapon = w;
      r.ps.weapon_state = kRtcwMpHandsReady;
      r.run(60, 16, cmd(w, kFire));
      r.ps.entity_flags ^= kEfMelee;
      r.run(20, 16, cmd(w));
    }
    r.end();
  }

  // Newly spawned, a spectator, the mounted gun fired held and tapped, dead (the weapon kept).
  r.begin("idle_hands");
  r.ps.move_flags |= kRtcwFlagRespawned;
  r.run(20, 16, cmd(kRtcwMpWeaponLuger, kFire));
  r.ps.move_flags = 0;
  r.ps.persistant[kPersTeam] = kTeamSpectator;
  r.run(20, 16, cmd(kRtcwMpWeaponLuger, kFire));
  r.ps.persistant[kPersTeam] = 1;
  r.ps.persistant[kMpPersMountedGun] = 1;
  r.run(60, 16, cmd(kRtcwMpWeaponLuger, kFire));
  for (int i = 0; i < 5; ++i) {
    r.run(3, 16, cmd(kRtcwMpWeaponLuger));
    r.run(2, 16, cmd(kRtcwMpWeaponLuger, kFire));
  }
  r.ps.persistant[kMpPersMountedGun] = 0;
  r.run(40, 16, cmd(kRtcwMpWeaponLuger, kFire));
  r.ps.stats[kRtcwStatHealth] = 0;
  r.ps.move_type = kRtcwMoveDead;
  r.run(20, 16, cmd(kRtcwMpWeaponMp40, kFire));
  r.end();

  // The class weapons waiting on their charge, for each class, in a team game and not.
  for (const int32_t g : {kGameWolf, int32_t{kRtcwGameSingle}}) {
    for (const int32_t cls : {kClassSoldier, kClassMedic, kClassEngineer, kClassLieutenant}) {
      r.begin("charges");
      r.rules.game_type = g;
      r.ps.stats[kRtcwStatPlayerClass] = cls;
      for (const int32_t w : {kRtcwMpWeaponPanzerfaust, kRtcwMpWeaponDynamite, kRtcwMpWeaponMedkit,
                              kRtcwMpWeaponAmmo, kRtcwMpWeaponSmokeGrenade, kRtcwMpWeaponPliers}) {
        r.run(30, 16, cmd(w));
        r.ps.class_weapon_time = r.time;
        r.run(40, 250, cmd(w, kFire));
        r.run(10, 16, cmd(w));
      }
      r.end();
    }
  }

  // Pistols tapped fast and held, in a team game and in the campaign's game type.
  for (const int32_t g : {kGameWolf, int32_t{kRtcwGameSingle}}) {
    for (const int32_t w : {kRtcwMpWeaponLuger, kRtcwMpWeaponColt, kRtcwMpWeaponSilencer}) {
      r.begin("tapped");
      r.rules.game_type = g;
      r.run(40, 16, cmd(w));
      for (int i = 0; i < 20; ++i) {
        r.run(1 + i % 3, 16, cmd(w, kFire));
        r.run(1 + i % 4, 16, cmd(w));
      }
      r.run(60, 16, cmd(w, kFire));
      r.end();
    }
  }

  r.begin("spread");
  for (const int32_t w :
       {kRtcwMpWeaponMp40, kRtcwMpWeaponSniperrifle, kRtcwMpWeaponSnooperscope,
        kRtcwMpWeaponVenomFull, kRtcwMpWeaponBar, kRtcwMpWeaponColt, kRtcwMpWeaponPanzerfaust}) {
    r.run(40, 16, cmd(w));
    for (int i = 0; i < 60; ++i)
      r.step(16, cmd(w, i % 7 == 0 ? kFire : 0, 0, static_cast<float>(i) * 3.5f,
                     static_cast<float>(i) * 0.7f));
    r.ps.velocity[0] = 260;
    r.ps.velocity[1] = -90;
    r.run(40, 16, cmd(w));
    r.ps.entity_flags |= kEfCrouching;
    r.ps.ground_entity = kRtcwEntityNone;
    r.run(30, 16, cmd(w, 0, 0, 40));
    r.ps.entity_flags &= ~kEfCrouching;
    r.ps.velocity[0] = r.ps.velocity[1] = 0;
    r.ps.ground_entity = kRtcwEntityWorld;
    r.run(80, 16, cmd(w));
  }
  r.ps.powerups[3] = 1;  // haste
  r.run(120, 16, cmd(kRtcwMpWeaponMp40, kFire));
  r.end();
}

void random_hands_mp(Rec& r, const char* name, int commands) {
  r.begin(name);
  core::Rng g = core::make_rng(name_seed(name) ^ 0xa5a5a5a5u);
  RtcwCommand c = cmd(kRtcwMpWeaponMp40);
  float yaw = 0, pitch = 0;
  for (int i = 0; i < commands; ++i) {
    const int32_t pick = core::int_in(g, 0, 99);
    if (pick < 6) c.weapon = static_cast<uint8_t>(core::int_in(g, 0, kRtcwMpWeaponCount + 1));
    if (pick >= 6 && pick < 30) c.buttons ^= kFire;
    if (pick >= 30 && pick < 34) c.weapon_buttons ^= kRtcwWeaponReload;
    if (pick >= 34 && pick < 36) c.holdable = static_cast<uint8_t>(core::int_in(g, 0, 15));
    if (pick >= 36 && pick < 38) c.holdable = 0;
    if (pick >= 38 && pick < 40) c.buttons ^= kRtcwButtonUseHoldable;
    if (pick == 40) r.water = core::int_in(g, 0, 3);
    if (pick == 41) r.ps.lean = r.ps.lean == 0 ? 8.0f : 0.0f;
    if (pick == 42) r.ps.entity_flags ^= kEfZooming;
    if (pick == 43) mp_reserve(r.ps, r.ps.weapon & 63) = 0;
    if (pick == 44) mp_reserve(r.ps, r.ps.weapon & 63) = 40;
    if (pick == 45)
      r.rules.game_type = r.rules.game_type == kGameWolf ? kRtcwGameSingle : kGameWolf;
    if (pick == 46) r.auto_reload = !r.auto_reload;
    if (pick == 47) r.ps.stats[kRtcwStatPlayerClass] = core::int_in(g, 0, 3);
    if (pick == 48) r.ps.class_weapon_time = r.time - core::int_in(g, 0, 50000);
    if (pick == 49) r.ps.entity_flags ^= kEfCrouching;
    yaw += static_cast<float>(core::int_in(g, -40, 40)) * 0.25f;
    pitch = static_cast<float>(core::int_in(g, -60, 60)) * 0.5f;
    c.angles[0] = rtcw_angle_to_short(pitch);
    c.angles[1] = rtcw_angle_to_short(yaw);
    const int msec = pick < 90 ? 16 : core::int_in(g, 1, 260);
    r.step(msec, c);
  }
  r.end();
}

}  // namespace

std::vector<std::string> rtcw_hands_recording(RtcwHandsStepper stepper, int every) {
  std::vector<std::string> out;
  Rec r{};
  r.stepper = stepper;
  r.every = every;
  r.out = &out;
  each_weapon(r);
  special_cases(r);
  random_hands(r, "random_a", 3000);
  random_hands(r, "random_b", 3000);
  random_hands(r, "random_c", 3000);
  return out;
}

std::vector<std::string> rtcw_hands_recording_mp(RtcwHandsStepper stepper, int every) {
  std::vector<std::string> out;
  Rec r{};
  r.stepper = stepper;
  r.every = every;
  r.out = &out;
  r.arm = armed_state_mp;
  r.base = team_rules();
  each_weapon_mp(r);
  special_cases_mp(r);
  random_hands_mp(r, "random_a", 3000);
  random_hands_mp(r, "random_b", 3000);
  random_hands_mp(r, "random_c", 3000);
  return out;
}

}  // namespace ge::classic
