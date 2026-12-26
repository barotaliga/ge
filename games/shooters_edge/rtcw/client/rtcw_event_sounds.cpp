// Return to Castle Wolfenstein's events as sounds (rtcw_event_sounds.hpp).
//
// ge:summary Return to Castle Wolfenstein's event tables: which file, channel, place and shake
// ge:keywords rtcw rtcw_event_sounds event-sounds cues footsteps weapon-fire echo impact blast
// ge:keywords ricochet voice pain sound-channel
// ge:skill audio classic shooter
// ge:test tests/rtcw_event_sounds_test.cpp
#include "shooters_edge/rtcw/client/rtcw_event_sounds.hpp"

#include <algorithm>

#include "shooters_edge/rtcw/client/rtcw_held.hpp"
#include "shooters_edge/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/rtcw/defs/rtcw_mp_items.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/rtcw/defs/rtcw_sp_weapons.hpp"

namespace shooters_edge::client {

namespace gc = ge::classic;
using Channel = RtcwChannel;
using From = RtcwCueFrom;
using Who = gc::RtcwCastCharacter;

namespace {

// The events this file answers that no rule of the server names.
enum Event : int32_t {  // NOLINT(performance-enum-size): compared with the state's 32 bits
  kStep = 1,
  kStepLast = 8,
  kSplashStep = 9,
  kSwim = 11,
  kFallSoft = 16,
  kFallDeadly = 19,
  kFallHurt10 = 20,
  kFallHurtLast = 23,
  kJumpPad = 24,
  kJump = 25,
  kWaterTouch = 26,
  kWaterLeave = 27,
  kWaterUnder = 28,
  kWaterClear = 29,
  kPickup = 30,
  kPickupAll = 32,
  kMountedShot = 44,
  kUseLast = 61,
  kBounce = 67,
  kFlesh = 70,
  kMissileHit = 72,
  kMissileMiss = 73,
  kGibHead = 79,
  kPain = 80,
  kCrouchedPain = 81,
  kDeath = 82,
  kDeathLast = 84,
  kQuadOn = 87,
  kSuitOn = 88,
  kRegenOn = 89,
  kGib = 90,
  kTaunt = 94,
  kSmallBlast = 107,
  kLargeBlast = 108,
  kBootFlesh = 109,
  kBootWall = 110,
  kBootMiss = 111,
  kSpitHit = 112,
  kSpitMiss = 113,
  kLidBounce = 121,
  kFlak = 122,
  kFlakLast = 125,
  kExert = 126,
  kExertLast = 128,
  kSpinUp = 104,
  kSniper = 135,
};

constexpr std::string_view kBlast = "sound/weapons/rocket/rocklx1a.wav",
                           kQuad = "sound/items/damage3.wav",
                           kMountedGun = "sound/weapons/mg42/37mm.wav",
                           kBoot = "sound/weapons/melee/fstatck.wav",
                           kGibSound = "sound/player/gibsplt1.wav";

void add(RtcwHeard& out, std::string_view name, Channel channel, From from = From::kEntity) {
  if (!name.empty()) out.cues.push_back({std::string(name), channel, from, true});
}

// One of the sounds of another game's weapon, by its own game's packs.
void add_worn(RtcwHeard& out, std::string_view name, Channel channel, From from = From::kEntity,
              float after_s = 0) {
  if (name.empty()) return;
  RtcwCue& cue = out.cues.emplace_back();
  cue.name = name;
  cue.channel = channel, cue.from = from;
  cue.worn = true, cue.after_s = after_s;
}

std::string numbered(std::string_view stem, int32_t number) {
  std::string s(stem);
  s += char('1' + number);
  s += ".wav";
  return s;
}

// Steps --------------------------------------------------------------------------------------

constexpr std::string_view kSteps = "sound/player/footsteps/";
enum Ground : uint8_t { kPlain, kMetal, kWood, kGrass, kGravel, kRoof, kSnow, kCarpet };
constexpr std::string_view kGroundStems[] = {"step",   "clank", "wood", "grass",
                                             "gravel", "roof",  "snow", "carpet"};
constexpr std::string_view kKindStems[] = {"step", "boot", "flesh", "mech", "energy"};

constexpr uint8_t on(Ground g) { return uint8_t(1u << g); }

// Whoever has steps of their own: on which grounds, in which folder, which grounds shake.
struct OwnSteps {
  std::string_view folder;
  RtcwCueShake shake;
  Who who;
  uint8_t grounds;
  bool first_on_metal;  // always the first recording there
  uint8_t shaking;
};
constexpr uint8_t kHard = on(kPlain) | on(kMetal) | on(kWood);
constexpr uint8_t kSoftToo = kHard | on(kGrass) | on(kGravel);
constexpr RtcwCueShake kHeavy{.05f, 400, 512}, kHeaviest{.08f, 500, 800};
constexpr OwnSteps kOwnSteps[] = {
    {"eliteguard/", {}, Who::kEliteGuard, kHard | on(kGravel), false, 0},
    {"zombie/", {}, Who::kZombie, on(kPlain) | on(kWood) | on(kGravel), false, 0},
    {"loper/", {}, Who::kLoper, kHard, false, 0},
    {"protosoldier/", kHeavy, Who::kProtosoldier, kSoftToo, false, kHard},
    {"supersoldier/", kHeaviest, Who::kSuperSoldier, kSoftToo, true, kHard},
    {"heinrich/", kHeaviest, Who::kHeinrich, on(kPlain), false, kHard},
    {"supersoldier/", kHeaviest, Who::kHeinrich, kSoftToo, true, kHard},
};

void step_heard(const RtcwSoundAsk& ask, RtcwHeard& out) {
  const auto ground = Ground(ask.event - kStep);
  if (ask.who == Who::kHelga && (kSoftToo & on(ground)) != 0)
    return add(out, "beastStep", Channel::kAuto);
  for (const OwnSteps& s : kOwnSteps) {
    if (s.who != ask.who || (s.grounds & on(ground)) == 0) continue;
    const std::string stem = std::string(kSteps).append(s.folder).append(kGroundStems[ground]);
    const bool first = s.first_on_metal && ground == kMetal;
    add(out, numbered(stem, first ? 0 : ask.step), Channel::kBody);
    if ((s.shaking & on(ground)) != 0) out.shakes.push_back(s.shake);
    return;
  }
  const std::string_view stem =
      ground == kPlain ? kKindStems[size_t(ask.steps)] : kGroundStems[ground];
  add(out, numbered(std::string(kSteps).append(stem), ask.step), Channel::kBody);
}

void splash_heard(const RtcwSoundAsk& ask, RtcwHeard& out) {
  add(out, numbered(std::string(kSteps) + "splash", ask.step), Channel::kBody);
}

// The body ----------------------------------------------------------------------------------

struct Simple {
  std::string_view name;
  int32_t event;
  Channel channel;
};
constexpr Simple kSimple[] = {
    {"sound/player/land1.wav", kFallSoft, Channel::kAuto},
    {"*fall1.wav", kFallHurt10, Channel::kAuto},
    {"*fall1.wav", kFallHurt10 + 1, Channel::kAuto},
    {"*fall2.wav", kFallHurt10 + 2, Channel::kAuto},
    {"*fall2.wav", kFallHurt10 + 3, Channel::kAuto},
    {"*jump1.wav", kJumpPad, Channel::kVoice},
    {"*jump1.wav", kJump, Channel::kVoice},
    {"*taunt.wav", kTaunt, Channel::kVoice},
    {"sound/player/watr_in.wav", kWaterTouch, Channel::kAuto},
    {"sound/player/watr_out.wav", kWaterLeave, Channel::kAuto},
    {"sound/player/watr_un.wav", kWaterUnder, Channel::kAuto},
    {"*gasp.wav", kWaterClear, Channel::kAuto},
    {"sound/weapons/underwaterfire.wav", gc::kRtcwSpEventNoFireUnderwater, Channel::kWeapon},
    {kGibSound, kGibHead, Channel::kBody},
    {kQuad, kQuadOn, Channel::kItem},
    {"sound/items/protect3.wav", kSuitOn, Channel::kItem},
    {"sound/items/regen.wav", kRegenOn, Channel::kItem},
    {"sound/weapons/melee/fstmiss.wav", kBootMiss, Channel::kAuto},
    {kBoot, kBootWall, Channel::kAuto},
    {"sound/weapons/mauser/mauserf1.wav", kSniper, Channel::kWeapon},
};

// What a match sounds otherwise, or alone; false: as the campaign.
bool match_heard(const RtcwSoundAsk& ask, RtcwHeard& out) {
  if (ask.event >= kFallDeadly && ask.event <= kFallHurtLast)
    return add(out, "sound/multiplayer/land_hurt.wav", Channel::kAuto), true;
  if (ask.event == kSpinUp) {
    if (ask.weapon == gc::kRtcwWeaponPanzerfaust)
      add(out, "sound/multiplayer/p_charge1.wav", Channel::kAuto);
    return true;
  }
  if (ask.event == gc::kRtcwSpEventChangeWeapon)
    return add(out, kRtcwSwitchSound, Channel::kAuto), true;
  if (ask.event != kRtcwMatchGunMended) return false;
  add(out, rtcw_weapon_sounds(gc::kRtcwWeaponMauser).reload, Channel::kWeapon);
  return true;
}

bool simple_heard(const RtcwSoundAsk& ask, RtcwHeard& out) {
  for (const Simple& s : kSimple) {
    if (s.event != ask.event) continue;
    add(out, s.name, s.channel);
    return true;
  }
  return false;
}

void voice_heard(const RtcwSoundAsk& ask, RtcwHeard& out) {
  const bool dying = ask.event <= kDeathLast;
  add(out, numbered(dying ? "*death" : "*exert", ask.event - (dying ? kDeath : kExert)),
      Channel::kVoice);
}

void gib_heard(const RtcwSoundAsk& ask, RtcwHeard& out) {
  const bool bones = ask.who == Who::kZombie;
  add(out, bones ? "sound/world/ceramicbreak.wav" : kGibSound, Channel::kVoice, From::kPlace);
}

// Things ------------------------------------------------------------------------------------

void pickup_heard(const RtcwSoundAsk& ask, RtcwHeard& out) {
  const auto items = ask.match ? gc::rtcw_mp_items() : gc::rtcw_sp_items();
  if (ask.parm < 1 || size_t(ask.parm) >= items.size()) return;
  const gc::RtcwSpItem& item = items[size_t(ask.parm)];
  if (!ask.picked.empty() && ask.event != kPickupAll) return add(out, ask.picked, Channel::kAuto);
  if (ask.event == kPickupAll) return add(out, item.pickup_sound, Channel::kAuto, From::kEars);
  // A power or a flag is heard by all through the other event.
  const bool shared = item.kind == gc::kRtcwItemPowerup || item.kind == gc::kRtcwItemTeam;
  const std::string_view its = ask.match ? "sound/misc/w_pkup.wav" : "sound/items/n_health.wav";
  add(out, shared ? its : item.pickup_sound, Channel::kAuto);
}

void use_heard(const RtcwSoundAsk& ask, RtcwHeard& out) {
  constexpr std::string_view kNothing = "sound/items/use_nothing.wav",
                             kPage = "sound/pickup/holdable/use_book.wav";
  constexpr std::string_view kUses[] = {kNothing,
                                        "sound/pickup/holdable/use_wine.wav",
                                        "sound/pickup/holdable/use_stamina.wav",
                                        kPage,
                                        kPage,
                                        kPage};
  const auto which = size_t(ask.event - gc::kRtcwSpEventUseItem0);
  add(out, which < std::size(kUses) ? kUses[which] : kNothing, Channel::kBody);
}

constexpr int32_t kSurfaceCeramic = 0x40, kSurfaceMetal = 0x1000, kSurfaceWood = 0x40000,
                  kSurfaceGrass = 0x80000, kSurfaceGravel = 0x100000, kSurfaceGlass = 0x200000,
                  kSurfaceSnow = 0x400000, kSurfaceRoof = 0x800000, kSurfaceCarpet = 0x2000000;

void bounce_heard(const RtcwSoundAsk& ask, RtcwHeard& out) {
  if (ask.worn != nullptr) return add_worn(out, ask.worn->bounce, Channel::kAuto);
  if (ask.weapon == gc::kRtcwWeaponDynamite)
    return add(out, "sound/weapons/dynamite/dynamite_bounce.wav", Channel::kAuto);
  struct Ground2 {
    int32_t surfaces;
    std::string_view files[2];
  };
  constexpr Ground2 kGrounds[] = {
      {kSurfaceWood,
       {"sound/weapons/grenade/hg_wood1a.wav", "sound/weapons/grenade/hg_wood2a.wav"}},
      {kSurfaceMetal | kSurfaceRoof | kSurfaceGlass,
       {"sound/weapons/grenade/hg_metal1a.wav", "sound/weapons/grenade/hg_metal2a.wav"}},
      {kSurfaceGrass | kSurfaceGravel | kSurfaceSnow | kSurfaceCarpet,
       {"sound/weapons/grenade/hg_dirt1a.wav", "sound/weapons/grenade/hg_dirt2a.wav"}},
      {-1, {"sound/weapons/grenade/hgrenb1a.wav", "sound/weapons/grenade/hgrenb2a.wav"}},
  };
  // The event carries the surface's flags without their low twelve bits; the last row is any.
  const int32_t surface = int32_t(uint32_t(ask.parm) << 12);
  const auto* row = std::begin(kGrounds);
  while (row->surfaces != -1 && (row->surfaces & surface) == 0) ++row;
  add(out, row->files[ask.roll & 1u], Channel::kAuto);
}

void lid_heard(const RtcwSoundAsk& ask, RtcwHeard& out) {
  constexpr std::string_view kLids[] = {"sound/weapons/flamebarrel/fbarrela.wav",
                                        "sound/weapons/flamebarrel/fbarrelb.wav"};
  add(out, kLids[ask.roll & 1u], Channel::kAuto);
}

// Weapons -----------------------------------------------------------------------------------

constexpr std::string_view kSmallEcho = "sound/weapons/mp40/mp40e1.wav",
                           kRifleEcho = "sound/weapons/mauser/mausere1.wav",
                           kFlight = "sound/weapons/rocket/rockfly.wav",
                           kLugerReload = "sound/weapons/luger/luger_reload.wav";
constexpr RtcwWeaponSounds kThrown{.fire = {"sound/weapons/grenade/grenlf1a.wav"},
                                   .reload = "sound/weapons/grenade/grenlf_reload.wav"};
constexpr RtcwWeaponSounds kFg42{.fire = {"sound/weapons/fg42/fg42f1.wav"},
                                 .echo = "sound/weapons/fg42/fg42e1.wav",
                                 .reload = "sound/weapons/fg42/fg42_reload.wav"};

constexpr RtcwWeaponSounds as(int32_t weapon, RtcwWeaponSounds sounds) {
  sounds.weapon = weapon;
  return sounds;
}

constexpr std::string_view kPackTossed = "sound/multiplayer/bag_toss.wav";
constexpr RtcwWeaponSounds kWeapons[] = {
    {.weapon = gc::kRtcwWeaponKnife,
     .fire = {"sound/weapons/knife/knife_slash1.wav", "sound/weapons/knife/knife_slash2.wav"}},
    {.weapon = gc::kRtcwWeaponLuger,
     .fire = {"sound/weapons/luger/lugerf1.wav"},
     .echo = kSmallEcho,
     .reload = kLugerReload,
     .chosen = "sound/weapons/luger/silencerremove.wav"},
    {.weapon = gc::kRtcwWeaponSilencer,
     .fire = {"sound/weapons/luger/silencerf1.wav"},
     .reload = kLugerReload,
     .chosen = "sound/weapons/luger/silencerattatch.wav"},
    {.weapon = gc::kRtcwWeaponColt,
     .fire = {"sound/weapons/colt/coltf1.wav"},
     .echo = kSmallEcho,
     .reload = "sound/weapons/colt/colt_reload.wav"},
    {.weapon = gc::kRtcwWeaponAkimbo,
     .fire = {"sound/weapons/colt/coltf1.wav"},
     .echo = kSmallEcho,
     .reload = "sound/weapons/colt/colt_reload2.wav"},
    {.weapon = gc::kRtcwWeaponMauser,
     .fire = {"sound/weapons/mauser/mauserf1.wav"},
     .echo = kRifleEcho,
     .last = "sound/weapons/mauser/mauserf1_last.wav",
     .reload = "sound/weapons/mauser/mauser_reload.wav"},
    {.weapon = gc::kRtcwWeaponSniperrifle,
     .fire = {"sound/weapons/mauser/sniperf1.wav"},
     .echo = kRifleEcho,
     .reload = "sound/weapons/mauser/sniper_reload.wav"},
    {.weapon = gc::kRtcwWeaponGarand,
     .fire = {"sound/weapons/garand/garandf1.wav"},
     .reload = "sound/weapons/garand/garand_reload.wav"},
    {.weapon = gc::kRtcwWeaponSnooperscope,
     .fire = {"sound/weapons/garand/snooperf1.wav"},
     .reload = "sound/weapons/garand/snooper_reload.wav"},
    {.weapon = gc::kRtcwWeaponThompson,
     .fire = {"sound/weapons/thompson/thompson.wav"},
     .echo = kSmallEcho,
     .reload = "sound/weapons/thompson/thompson_reload.wav",
     .overheat = "sound/weapons/thompson/thompson_overheat.wav"},
    {.weapon = gc::kRtcwWeaponMp40,
     .fire = {"sound/weapons/mp40/mp40f1.wav"},
     .echo = kSmallEcho,
     .reload = "sound/weapons/mp40/mp40_reload.wav",
     .overheat = "sound/weapons/mp40/mp40_overheat.wav"},
    {.weapon = gc::kRtcwWeaponSten,
     .fire = {"sound/weapons/sten/stenf1.wav"},
     .reload = "sound/weapons/sten/sten_reload.wav",
     .overheat = "sound/weapons/sten/sten_overheat.wav"},
    as(gc::kRtcwWeaponFg42, kFg42),
    as(gc::kRtcwWeaponFg42scope, kFg42),
    {.weapon = gc::kRtcwWeaponPanzerfaust,
     .fire = {"sound/weapons/rocket/rocklf1a.wav"},
     .reload = "sound/weapons/rocket/rocklf_reload.wav",
     .flight = kFlight},
    {.weapon = gc::kRtcwWeaponMortar,
     .fire = {"sound/weapons/mortar/mortarf1.wav"},
     .flight = kFlight},
    as(gc::kRtcwWeaponGrenadeLauncher, kThrown),
    as(gc::kRtcwWeaponGrenadePineapple, kThrown),
    {.weapon = gc::kRtcwWeaponVenom,
     .fire = {"sound/weapons/venom/venomf1.wav"},
     .reload = "sound/weapons/venom/venom_reload.wav",
     .overheat = "sound/weapons/venom/venom_overheat.wav"},
    {.weapon = gc::kRtcwWeaponTesla,
     .fire = {"sound/weapons/tesla/teslaf1.wav"},
     .reload = "sound/weapons/tesla/tesla_reload.wav",
     .overheat = "sound/weapons/tesla/tesla_overheat.wav"},
    {.weapon = gc::kRtcwWeaponGauntlet, .fire = {kBoot}},
    {.weapon = kRtcwHeldMedPack, .fire = {kPackTossed}},
    {.weapon = kRtcwHeldAmmoPack, .fire = {kPackTossed}},
};

// A shot's echo reaches the ears from its own side, and only from so far.
void echo_heard(std::string_view echo, float distance, RtcwHeard& out) {
  constexpr float kFrom = 512, kTo = 4096;
  if (echo.empty() || distance <= kFrom || distance >= kTo) return;
  out.cues.push_back({std::string(echo), Channel::kWeapon, From::kToward, false});
}

bool thrown(int32_t weapon) {
  return weapon == gc::kRtcwWeaponGrenadeLauncher || weapon == gc::kRtcwWeaponGrenadePineapple ||
         weapon == gc::kRtcwWeaponDynamite;
}

void worn_samples_heard(const RtcwSoundAsk& ask, RtcwHeard& out) {
  if (ask.worn->shots.empty()) return add_worn(out, ask.worn->fire, Channel::kWeapon);
  uint32_t roll = ask.roll;
  for (const RtcwWornSample& one : ask.worn->shots) {
    std::string file = one.file;
    if (const size_t at = file.find('#'); at != std::string::npos && one.choices > 0) {
      const auto choices = static_cast<uint32_t>(one.choices);
      file[at] = static_cast<char>('1' + roll % choices);
      roll /= choices;
    }
    // What follows the shot doesn't cut it.
    add_worn(out, file, one.after_s > 0 ? Channel::kAuto : Channel::kWeapon, From::kEntity,
             one.after_s);
  }
}

// How a round, a nail or a bolt ends on a wall.
void worn_wall_heard(const RtcwWornLook& worn, uint32_t roll, RtcwHeard& out) {
  if (!worn.walls.empty())
    add_worn(out, worn.walls[roll % worn.walls.size()], Channel::kAuto, From::kPlace);
}

// A beam is heard as it starts, and again every so often while it lasts.
void worn_shot_heard(const RtcwSoundAsk& ask, RtcwHeard& out) {
  if (ask.quad) add(out, kQuad, Channel::kItem);
  if (ask.worn->line != RtcwWornLine::kBeam || !ask.already_firing) worn_samples_heard(ask, out);
  if (ask.hisses) add_worn(out, ask.worn->again, Channel::kAuto);
}

void shot_heard(const RtcwSoundAsk& ask, RtcwHeard& out) {
  if (ask.mounted) {
    if (!ask.scripted_gun) add(out, kMountedGun, Channel::kWeapon);
    return;
  }
  if (ask.weapon == gc::kRtcwWeaponNone) return;
  if (ask.worn != nullptr) return worn_shot_heard(ask, out);
  if (ask.weapon == gc::kRtcwWeaponFlamethrower && ask.already_firing) return;
  if (thrown(ask.weapon) && ask.low_throw) return;
  if (ask.quad) add(out, kQuad, Channel::kItem);

  const RtcwWeaponSounds& w = rtcw_weapon_sounds(ask.weapon);
  const bool last = ask.event == gc::kRtcwSpEventFireLast && !w.last.empty();
  const size_t choices = w.fire[1].empty() ? 1 : 2;
  const std::string_view fire = last ? w.last : w.fire[ask.roll % choices];
  add(out, fire, Channel::kWeapon);
  if (!fire.empty()) echo_heard(rtcw_weapon_echo(ask.weapon, ask.match), ask.distance, out);
}

// A mounted gun's own event: it is heard as it shakes (in a match, from afar), then as any shot
// of it is.
void mounted_heard(const RtcwSoundAsk& ask, RtcwHeard& out) {
  if (ask.match) {
    echo_heard("sound/multiplayer/mg42_far.wav", ask.distance, out);
  } else {
    out.shakes.push_back({.05f, 100, 100});
    add(out, kMountedGun, Channel::kWeapon);
  }
  shot_heard(ask, out);
}

void hands_heard(const RtcwSoundAsk& ask, RtcwHeard& out) {
  const RtcwWeaponSounds& w = rtcw_weapon_sounds(ask.weapon);
  const bool own = ask.worn == nullptr;  // another game's are not reloaded and do not heat
  if (own && ask.event == gc::kRtcwSpEventOverheat) add(out, w.overheat, Channel::kAuto);
  if (own && ask.event == gc::kRtcwSpEventFillClip) add(out, w.reload, Channel::kWeapon);
  if (ask.event != gc::kRtcwSpEventNoAmmo) return;
  if (!own) return add_worn(out, ask.worn->empty, Channel::kAuto);
  if (!thrown(ask.weapon)) add(out, kRtcwNoAmmoSound, Channel::kAuto);
}

// Hits --------------------------------------------------------------------------------------

struct Blast {
  int32_t weapon;
  RtcwCueShake shake;
  std::string_view sound = kBlast;
  std::string_view far = {};  // heard by everyone, wherever
  float ahead = 0;            // in a match: how near the ears the far sound stands
};
// Dynamite's shake is felt over most of a map, far past the jolt's reach: it stays its own.
constexpr Blast kBlasts[] = {
    {gc::kRtcwWeaponGrenadeLauncher, {.15f, 1000, 600, true}, kBlast, {}, 1400},
    {gc::kRtcwWeaponGrenadePineapple, {.15f, 1000, 600, true}, kBlast, {}, 1400},
    {gc::kRtcwWeaponPanzerfaust, {.15f, 800, 1000, true}, kBlast, {}, 800},
    {gc::kRtcwWeaponMortar, {.15f, 600, 700, true}, kBlast, {}, 1200},
    {gc::kRtcwWeaponDynamite,
     {.25f, 2800, 8192},
     "sound/weapons/dynamite/dynamite_exp.wav",
     "sound/weapons/dynamite/dynamite_exp_dist.wav",
     400},
    {gc::kRtcwWeaponVeryBigExplosion, {.2f, 1000, 1200, true}, kBlast, {}, 800},
};

// A match's blast from afar: from its own side, once the shaking of the view can't tell it.
void far_blast_heard(const Blast& b, float distance, RtcwHeard& out) {
  constexpr float kFrom = 1200, kTo = 8000;
  if (distance <= kFrom || distance >= kTo) return;
  const std::string_view name = b.far.empty() ? "sound/multiplayer/artillery_exp01.wav" : b.far;
  out.cues.push_back({std::string(name), Channel::kWeapon, From::kToward, false, b.ahead});
}

void blast_heard(const RtcwSoundAsk& ask, int32_t weapon, RtcwHeard& out) {
  // No other game shakes the view at a blast.
  if (ask.worn != nullptr) {
    add_worn(out, ask.worn->blast, Channel::kAuto, From::kPlace);
    if (ask.event == kMissileMiss) worn_wall_heard(*ask.worn, ask.roll, out);
    return;
  }
  for (const Blast& b : kBlasts) {
    if (b.weapon != weapon) continue;
    add(out, b.sound, Channel::kAuto, From::kPlace);
    if (ask.match)
      far_blast_heard(b, ask.distance, out);
    else
      add(out, b.far, Channel::kAuto, From::kEars);
    out.shakes.push_back(b.shake);
  }
  if (weapon == gc::kRtcwWeaponKnife)
    add(out, "sound/weapons/knife/knife_hitwall1.wav", Channel::kAuto, From::kPlace);
}

void body_hit_heard(const RtcwSoundAsk& ask, RtcwHeard& out) {
  if (ask.worn != nullptr) {
    add_worn(out, ask.worn->body, Channel::kWeapon, From::kPlace);
    return blast_heard(ask, ask.weapon, out);
  }
  if (ask.weapon == gc::kRtcwWeaponKnife) {
    out.cues.push_back({numbered("sound/weapons/knife/knife_hit", int32_t(ask.roll & 3u)),
                        Channel::kWeapon, From::kPlace, true});
    if (ask.own) out.shakes.push_back({.03f, 500, 100});
  }
  if (ask.weapon != gc::kRtcwWeaponGrenadeLauncher && ask.weapon != gc::kRtcwWeaponPanzerfaust)
    return;
  out.shakes.push_back({.1f, 500, 100, true});
  blast_heard(ask, ask.weapon, out);
}

void flesh_heard(const RtcwSoundAsk& ask, RtcwHeard& out) {
  const bool plated = ask.who == Who::kProtosoldier || ask.who == Who::kSuperSoldier;
  add(out, plated ? "bulletHitFleshMetal" : "bulletHitFlesh", Channel::kBody,
      ask.own ? From::kEntity : From::kThrice);
  if (ask.event == kBootFlesh) add(out, kBoot, Channel::kAuto);
}

std::string_view whine(uint32_t roll) {
  constexpr std::string_view kWhines[] = {"", "sound/weapons/machinegun/ric3.wav",
                                          "sound/weapons/machinegun/ric2.wav",
                                          "sound/weapons/machinegun/ric1.wav"};
  const uint32_t r = roll & 31u;
  return r < std::size(kWhines) ? kWhines[r] : std::string_view();
}

std::string_view surface_stem(int32_t surface) {
  struct Stem {
    int32_t surface;
    std::string_view stem;
  };
  constexpr Stem kStems[] = {{kSurfaceMetal, "sound/weapons/bullethit_metal"},
                             {kSurfaceWood, "sound/weapons/bullethit_wood"},
                             {kSurfaceCeramic, "sound/weapons/bullethit_ceramic"},
                             {kSurfaceGlass, "sound/weapons/bullethit_glass"}};
  for (const Stem& s : kStems)
    if ((s.surface & surface) != 0) return s.stem;
  return {};
}

bool scoped(int32_t weapon) {
  return weapon == gc::kRtcwWeaponFg42scope || weapon == gc::kRtcwWeaponSniperrifle ||
         weapon == gc::kRtcwWeaponSnooperscope;
}

// The table ---------------------------------------------------------------------------------

struct Answer {
  int32_t first, last;
  void (*heard)(const RtcwSoundAsk&, RtcwHeard&);
};
constexpr Answer kAnswers[] = {
    {kStep, kStepLast, step_heard},
    {kSplashStep, kSwim, splash_heard},
    {kPickup, kPickup, pickup_heard},
    {kPickupAll, kPickupAll, pickup_heard},
    {gc::kRtcwSpEventNoAmmo, gc::kRtcwSpEventOverheat, hands_heard},
    {gc::kRtcwSpEventFire, gc::kRtcwSpEventFireLast, shot_heard},
    {kMountedShot, kMountedShot, mounted_heard},
    {gc::kRtcwSpEventUseItem0, kUseLast, use_heard},
    {kBounce, kBounce, bounce_heard},
    {kFlesh, kFlesh, flesh_heard},
    {kBootFlesh, kBootFlesh, flesh_heard},
    {kMissileHit, kMissileHit, body_hit_heard},
    {kDeath, kDeathLast, voice_heard},
    {kExert, kExertLast, voice_heard},
    {kGib, kGib, gib_heard},
    {kLidBounce, kLidBounce, lid_heard},
    {kRtcwMatchGunFlesh, kRtcwMatchGunFlesh, flesh_heard},
};

}  // namespace

void RtcwStepTurn::turn(uint32_t roll) {
  const auto next = uint8_t(roll & 3u);
  at = next == at ? uint8_t((at + 1u) & 3u) : next;
}

void rtcw_event_heard(const RtcwSoundAsk& ask, RtcwHeard& out) {
  if (ask.match && match_heard(ask, out)) return;
  if (simple_heard(ask, out)) return;
  for (const Answer& a : kAnswers)
    if (ask.event >= a.first && ask.event <= a.last) return a.heard(ask, out);
  if (ask.event == gc::kRtcwSpEventGrenadeSuicide)
    blast_heard(ask, gc::kRtcwWeaponGrenadeLauncher, out);
  if (ask.event == kMissileMiss || ask.event == kSpitHit || ask.event == kSpitMiss)
    blast_heard(ask, ask.weapon, out);
  if (ask.event == kLargeBlast) blast_heard(ask, gc::kRtcwWeaponVeryBigExplosion, out);
  if (ask.event == kSmallBlast) {
    add(out, kBlast, Channel::kAuto, From::kPlace);
    out.shakes.push_back({.05f, 300, 300, true});
  }
  if (ask.event >= kFlak && ask.event <= kFlakLast)
    add(out, "sound/weapons/flak/flak.wav", Channel::kWeapon);
  // The player's own pain is told by the health lost (`rtcw_pain_voice`), a character's by the
  // server.
  const bool hurt = ask.event == kPain || ask.event == kCrouchedPain;
  if (hurt && !ask.own && ask.who == Who::kNone)
    add(out, rtcw_pain_voice(ask.parm), Channel::kVoice);
}

void rtcw_wall_heard(const RtcwWallHit& hit, RtcwHeard& out) {
  constexpr float kNear = 384;
  if (hit.worn != nullptr) {
    if (!hit.into_water) worn_wall_heard(*hit.worn, hit.roll, out);
    return;
  }
  if (hit.weapon == gc::kRtcwWeaponKnife) return blast_heard({}, hit.weapon, out);
  if (hit.sparks) add(out, whine(hit.roll), Channel::kAuto, From::kPlace);
  if (hit.into_water) return;
  const uint32_t roll = hit.roll >> 5;
  const std::string_view stem = surface_stem(hit.surface);
  if (!stem.empty() && (scoped(hit.weapon) || hit.distance < kNear))
    add(out, numbered(stem, int32_t(roll % 3)), Channel::kAuto, From::kPlace);
  else
    add(out, whine(roll), Channel::kAuto, From::kPlace);
}

const RtcwWeaponSounds& rtcw_weapon_sounds(int32_t weapon) {
  static constexpr RtcwWeaponSounds kNone;
  for (const RtcwWeaponSounds& w : kWeapons)
    if (w.weapon == weapon) return w;
  return kNone;
}

std::string_view rtcw_weapon_echo(int32_t weapon, bool match) {
  if (match && weapon == gc::kRtcwWeaponThompson) return "sound/multiplayer/thompson_far.wav";
  if (match && weapon == gc::kRtcwWeaponVenom) return "sound/multiplayer/venom_far.wav";
  if (match && weapon == gc::kRtcwWeaponPanzerfaust) return "sound/multiplayer/artillery_exp01.wav";
  return rtcw_weapon_sounds(weapon).echo;
}

std::string_view rtcw_grenade_tick(int32_t before_ms, int32_t now_ms) {
  constexpr std::string_view kTicks[] = {
      "sound/weapons/grenade/grenpulse1.wav", "sound/weapons/grenade/grenpulse2.wav",
      "sound/weapons/grenade/grenpulse3.wav", "sound/weapons/grenade/grenpulse4.wav"};
  const int32_t second = now_ms / 1000;
  const bool passed = now_ms > 0 && before_ms % 1000 < now_ms % 1000;
  return passed && size_t(second) < std::size(kTicks) ? kTicks[second] : std::string_view();
}

std::string_view rtcw_pain_voice(int32_t health) {
  constexpr std::string_view kCries[] = {"*pain25_1.wav", "*pain50_1.wav", "*pain75_1.wav",
                                         "*pain100_1.wav"};
  return kCries[std::clamp(health, 0, 99) / 25];
}

std::string rtcw_voice_file(std::string_view model, std::string_view cue) {
  return std::string("sound/player/").append(model).append("/").append(cue.substr(1));
}

std::string rtcw_voice_stand_in(std::string_view cue) { return rtcw_voice_file("bj2", cue); }

}  // namespace shooters_edge::client
