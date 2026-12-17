// Quake III Arena's events as sound cues: q3_event_sounds.hpp.
//
// Two tables carry it: the events that always play one file (a `#` in it is a digit drawn from
// 1 up to the row's count), and each weapon's files for its shot and for where the shot ends.
// What is left is the few events that read their number: an item's own pickup sound, the
// holdable used, the health a hurt player is left with.
//
// ge:summary Quake III Arena's events as sound cues: the tables by event and by weapon
// ge:keywords q3 event-sounds cues footsteps weapon-fire item-pickup impact voice pain
// ge:skill shooter audio
// ge:test tests/shooters_edge_q3_event_sounds_test.cpp
#include "shooters_edge/q3/client/q3_event_sounds.hpp"

#include <iterator>
#include <span>
#include <utility>

#include "shooters_edge/q3/defs/q3_defs.hpp"
#include "shooters_edge/q3/defs/q3_items.hpp"

namespace shooters_edge::client {
namespace {

namespace gc = ge::classic;
using From = Q3CueFrom;

struct EventRow {
  std::string_view file;
  int32_t event = 0;
  int count = 1;  // the files a `#` picks among
  int channel = kQ3ChanAny;
  From from = From::entity;
};

// In the order a client meets them; an event may have more than one row.
constexpr EventRow kByEvent[] = {
    {"*+step#.wav", gc::kQ3EvFootstep, 4, kQ3ChanBody},  // the figure's own kind
    {"player/footsteps/clank#.wav", gc::kQ3EvFootstepMetal, 4, kQ3ChanBody},
    {"player/footsteps/splash#.wav", gc::kQ3EvFootSplash, 4, kQ3ChanBody},
    {"player/footsteps/splash#.wav", gc::kQ3EvFootWade, 4, kQ3ChanBody},
    {"player/footsteps/splash#.wav", gc::kQ3EvSwim, 4, kQ3ChanBody},
    {"player/land1.wav", gc::kQ3EvFallShort},
    {"*pain100_1.wav", gc::kQ3EvFallMedium, 1, kQ3ChanVoice},
    {"*fall1.wav", gc::kQ3EvFallFar},
    {"world/jumppad.wav", gc::kQ3EvJumpPad, 1, kQ3ChanVoice, From::place},
    {"*jump1.wav", gc::kQ3EvJumpPad, 1, kQ3ChanVoice},
    {"*jump1.wav", gc::kQ3EvJump, 1, kQ3ChanVoice},
    {"*taunt.wav", gc::kQ3EvTaunt, 1, kQ3ChanVoice},
    {"player/watr_in.wav", gc::kQ3EvWaterTouch},
    {"player/watr_out.wav", gc::kQ3EvWaterLeave},
    {"player/watr_un.wav", gc::kQ3EvWaterUnder},
    {"*gasp.wav", gc::kQ3EvWaterClear},
    {"weapons/change.wav", gc::kQ3EvChangeWeapon},
    {"items/respawn1.wav", gc::kQ3EvItemRespawn},
    {"items/respawn1.wav", gc::kQ3EvItemPop},
    {"world/telein.wav", gc::kQ3EvPlayerTeleportIn},
    {"world/teleout.wav", gc::kQ3EvPlayerTeleportOut},
    {"weapons/grenade/hgrenb#a.wav", gc::kQ3EvGrenadeBounce, 2},
    {"weapons/proxmine/wstbactv.wav", gc::kQ3EvProximityMineTrigger},
    {"*death1.wav", gc::kQ3EvDeath1, 1, kQ3ChanVoice},
    {"*death2.wav", gc::kQ3EvDeath2, 1, kQ3ChanVoice},
    {"*death3.wav", gc::kQ3EvDeath3, 1, kQ3ChanVoice},
    {"items/damage3.wav", gc::kQ3EvPowerupQuad, 1, kQ3ChanItem},
    {"items/protect3.wav", gc::kQ3EvPowerupBattleSuit, 1, kQ3ChanItem},
    {"items/regen.wav", gc::kQ3EvPowerupRegeneration, 1, kQ3ChanItem},
    {"player/gibsplt1.wav", gc::kQ3EvGibPlayer, 1, kQ3ChanBody},
    {"items/kam_explode.wav", gc::kQ3EvKamikaze, 1, kQ3ChanAny, From::listener},
    {"items/invul_juiced.wav", gc::kQ3EvJuiced, 1, kQ3ChanBody, From::place},
};

// The struck sounds of an obelisk and of an invulnerability sphere: three files, the first
// twice as likely as each of the others.
std::string struck(std::string_view stem, uint32_t roll) {
  const uint32_t chance = roll % 4u;
  std::string out(stem);
  out += "_0";
  out += char('0' + (chance < 2 ? 1 : chance));
  out += ".wav";
  return out;
}

struct WeaponRow {
  std::string_view shot;       // fired
  std::string_view ends = {};  // where its shot meets a wall
  int32_t weapon = 0;
  int shots = 1, ending = 1;  // the files a `#` in each picks among
  bool on_players = false;    // the same when it meets a player
  // Its end drawn from four even chances, one file each and this file the fourth too (0: the
  // `ending` files drawn evenly): the ricochet and the bolt's hit favour one of their three.
  int favoured = 0;
  // Its end on metal and on a body, where it has its own (none: `ends`).
  std::string_view on_metal = {}, on_flesh = {};
};

constexpr WeaponRow kByWeapon[] = {
    {"weapons/melee/fstatck.wav", {}, gc::kQ3Gauntlet},
    {"weapons/machinegun/machgf#b.wav", "weapons/machinegun/ric#.wav", gc::kQ3Machinegun, 4, 3,
     false, 3},
    {"weapons/shotgun/sshotf1b.wav", {}, gc::kQ3Shotgun},
    {"weapons/grenade/grenlf1a.wav", "weapons/rocket/rocklx1a.wav", gc::kQ3GrenadeLauncher, 1, 1,
     true},
    {"weapons/rocket/rocklf1a.wav", "weapons/rocket/rocklx1a.wav", gc::kQ3RocketLauncher, 1, 1,
     true},
    {"weapons/lightning/lg_fire.wav", "weapons/lightning/lg_hit#.wav", gc::kQ3LightningGun, 1, 3,
     false, 2},
    {"weapons/railgun/railgf1a.wav", "weapons/plasma/plasmx1a.wav", gc::kQ3Railgun},
    {"weapons/plasma/hyprbf1a.wav", "weapons/plasma/plasmx1a.wav", gc::kQ3PlasmaGun},
    {"weapons/bfg/bfg_fire.wav", "weapons/rocket/rocklx1a.wav", gc::kQ3Bfg},
    {"weapons/rocket/rocklf1a.wav", {}, gc::kQ3GrapplingHook},
    {"weapons/nailgun/wnalfire.wav", "weapons/nailgun/wnalimpd.wav", gc::kQ3Nailgun, 1, 1, true, 0,
     "weapons/nailgun/wnalimpm.wav", "weapons/nailgun/wnalimpl.wav"},
    {"weapons/vulcan/vulcanf#b.wav", {}, gc::kQ3Chaingun, 4},
    {"weapons/proxmine/wstbfire.wav", "weapons/proxmine/wstbexpl.wav", gc::kQ3ProxLauncher, 1, 1,
     true},
};

// Where a mine sticks, by what it sticks to.
constexpr std::string_view kMineOnFlesh = "weapons/proxmine/wstbimpl.wav",
                           kMineOnMetal = "weapons/proxmine/wstbimpm.wav",
                           kMineOnWall = "weapons/proxmine/wstbimpd.wav";

const WeaponRow* weapon_row(int32_t weapon) {
  for (const WeaponRow& row : kByWeapon)
    if (row.weapon == weapon) return &row;
  return nullptr;
}

// `file` with its `#` drawn from 1..`count` by `roll`, or with `favoured` from four chances
// (WeaponRow::favoured). The lightning gun's first hit has no digit in its name.
std::string drawn(std::string_view file, int count, uint32_t roll, int favoured = 0) {
  std::string out(file);
  const size_t at = out.find('#');
  if (at == std::string::npos) return out;
  int pick = 1 + static_cast<int>(roll % static_cast<uint32_t>(count));
  if (favoured > 0) {
    const int chance = static_cast<int>(roll % 4u);
    pick = chance < count ? chance + 1 : favoured;
  }
  if (pick == 1 && file.starts_with("weapons/lightning/lg_hit"))
    out.erase(at, 1);
  else
    out[at] = static_cast<char>('0' + pick);
  return out;
}

void add(std::vector<Q3SoundCue>& out, std::string name, int channel = kQ3ChanAny,
         From from = From::entity) {
  if (!name.empty()) out.push_back({std::move(name), channel, from});
}

// An item's own sound, as its row names it under the sound folder.
std::string pickup_of(int32_t row) {
  const std::span<const gc::Q3Item> items = gc::q3_items(true);
  if (row <= 0 || static_cast<size_t>(row) >= items.size()) return {};
  std::string_view file = items[static_cast<size_t>(row)].pickup_sound;
  if (file.starts_with("sound/")) file.remove_prefix(6);
  return std::string(file);
}

}  // namespace

std::string_view q3_pain_voice(int health) {
  return health < 25   ? "*pain25_1.wav"
         : health < 50 ? "*pain50_1.wav"
         : health < 75 ? "*pain75_1.wav"
                       : "*pain100_1.wav";
}

std::string q3_voice_file(std::string_view figure, std::string_view cue) {
  figure = figure.substr(0, figure.find('/'));
  if (figure.empty() || figure.find("..") != std::string_view::npos) figure = "sarge";
  if (cue.starts_with('*')) cue.remove_prefix(1);
  std::string out = "player/";
  out += figure;
  out += '/';
  out += cue;
  return out;
}

std::string q3_voice_stand_in(std::string_view file) {
  constexpr std::string_view kFolder = "player/", kFirst = "sarge";
  if (!file.starts_with(kFolder)) return {};
  const std::string_view rest = file.substr(kFolder.size());
  const size_t stroke = rest.find('/');
  if (stroke == std::string_view::npos) return {};
  const std::string_view figure = rest.substr(0, stroke);
  // The steps' folder sits beside the figures' and is nobody's voice.
  if (figure == kFirst || figure == "footsteps") return {};
  std::string out(kFolder);
  out += kFirst;
  out += rest.substr(stroke);
  return out;
}

bool q3_figure_step(std::string_view file, Q3FigureStep& out) {
  constexpr std::string_view kFolder = "player/", kStep = "/+step", kEnd = ".wav";
  const size_t at = file.find(kStep);
  if (!file.starts_with(kFolder) || at == std::string_view::npos || at <= kFolder.size())
    return false;
  const std::string_view tail = file.substr(at + kStep.size());
  if (tail.size() != 1 + kEnd.size() || !tail.ends_with(kEnd) || tail[0] < '1' || tail[0] > '4')
    return false;
  out.figure = file.substr(kFolder.size(), at - kFolder.size());
  out.number = tail[0];
  return out.figure.find('/') == std::string_view::npos;
}

std::string q3_step_file(gc::Q3Footsteps kind, char number) {
  constexpr std::string_view kWords[] = {"step", "boot", "flesh", "mech", "energy"};
  const auto row = static_cast<size_t>(kind);
  std::string out = "player/footsteps/";
  out += kWords[row < std::size(kWords) ? row : 0];
  out += number;
  out += ".wav";
  return out;
}

namespace {

// A file of a worn row's ("-": none).
bool named(std::string_view file) { return !file.empty() && file != "-"; }

// What another game's missile is heard by where it ends (`on_wall`: on no body): its blast, or a
// nail's tink off a wall (one in five a ricochet), or a bolt's hiss; nothing else.
std::string worn_end(const profiles::WeaponRow& row, bool on_wall, uint32_t roll) {
  if (named(row.blast_sound)) return std::string(row.blast_sound);
  if (!on_wall) return {};
  if (row.fire == profiles::Fire::spike) {
    if (roll % 5 != 0) return "weapons/tink1.wav";
    const uint32_t ric = (roll / 5) & 3;
    return ric == 1 ? "weapons/ric1.wav" : ric == 2 ? "weapons/ric2.wav" : "weapons/ric3.wav";
  }
  if (row.fire == profiles::Fire::q2_blaster || row.fire == profiles::Fire::q2_hyperblaster)
    return "weapons/lashit.wav";
  return {};
}

}  // namespace

void q3_event_cues(const Q3SoundAsk& ask, std::vector<Q3SoundCue>& out) {
  // Another game's weapon in the slot: its own fire, and its missile's end, in the slot's place.
  if (ask.worn != nullptr) {
    switch (ask.event) {
      case gc::kQ3EvFireWeapon:
        if (ask.held_beam && ask.worn->fire == profiles::Fire::beam) return;
        if (ask.quad) add(out, "items/damage3.wav", kQ3ChanItem);
        if (named(ask.worn->fire_sound)) add(out, std::string(ask.worn->fire_sound), kQ3ChanWeapon);
        return;
      case gc::kQ3EvMissileHit:
      case gc::kQ3EvMissileMiss:
      case gc::kQ3EvMissileMissMetal:
        add(out, worn_end(*ask.worn, ask.event != gc::kQ3EvMissileHit, ask.roll));
        return;
      case gc::kQ3EvGrenadeBounce:
        if (named(ask.worn->land_sound)) add(out, std::string(ask.worn->land_sound));
        return;
      default:
        break;
    }
  }
  for (const EventRow& row : kByEvent)
    if (row.event == ask.event)
      add(out, drawn(row.file, row.count, ask.roll), row.channel, row.from);

  const WeaponRow* arm = weapon_row(ask.weapon);
  const auto ends = [&](bool on_player, bool on_metal = false) {
    if (arm == nullptr || (on_player && !arm->on_players)) return;
    const std::string_view own = on_player ? arm->on_flesh : on_metal ? arm->on_metal : "";
    add(out,
        own.empty() ? drawn(arm->ends, arm->ending, ask.roll, arm->favoured) : std::string(own));
  };
  switch (ask.event) {
    case gc::kQ3EvFireWeapon:
      if (ask.held_beam && ask.weapon == gc::kQ3LightningGun) break;
      if (ask.quad) add(out, "items/damage3.wav", kQ3ChanItem);
      if (arm != nullptr) add(out, drawn(arm->shot, arm->shots, ask.roll), kQ3ChanWeapon);
      break;
    case gc::kQ3EvMissileHit:
      ends(true);
      break;
    case gc::kQ3EvMissileMiss:
    case gc::kQ3EvMissileMissMetal:
      ends(false, ask.event == gc::kQ3EvMissileMissMetal);
      break;
    case gc::kQ3EvProximityMineStick:
      add(out, std::string((ask.parm & gc::kQ3SurfFlesh) != 0        ? kMineOnFlesh
                           : (ask.parm & gc::kQ3SurfMetalSteps) != 0 ? kMineOnMetal
                                                                     : kMineOnWall));
      break;
    case gc::kQ3EvBulletHitWall:
      arm = weapon_row(gc::kQ3Machinegun);
      ends(false);
      break;
    case gc::kQ3EvRailTrail:
      arm = weapon_row(gc::kQ3Railgun);
      if (ask.parm != kQ3NoWall) ends(false);
      break;
    case gc::kQ3EvItemPickup: {
      // A power or a flag is heard by everyone with its own sound (its global event); the one
      // who took it hears the plain health pickup's beside it.
      const std::span<const gc::Q3Item> items = gc::q3_items(true);
      const bool shared = ask.parm > 0 && static_cast<size_t>(ask.parm) < items.size() &&
                          (items[static_cast<size_t>(ask.parm)].kind == gc::kQ3ItemPowerup ||
                           items[static_cast<size_t>(ask.parm)].kind == gc::kQ3ItemTeam);
      add(out, shared ? std::string("items/n_health.wav") : pickup_of(ask.parm));
      break;
    }
    case gc::kQ3EvGlobalItemPickup:
      add(out, pickup_of(ask.parm), kQ3ChanAny, From::listener);
      break;
    case gc::kQ3EvPain:
      add(out, std::string(q3_pain_voice(ask.parm)), kQ3ChanVoice);
      break;
    case gc::kQ3EvObeliskPain:
      add(out, struck("items/obelisk_hit", ask.roll), kQ3ChanBody, From::place);
      break;
    case gc::kQ3EvInvulnerabilityImpact:
      add(out, struck("items/invul_impact", ask.roll), kQ3ChanBody, From::place);
      break;
    default:
      if (ask.event >= gc::kQ3EvUseItem0 && ask.event <= gc::kQ3EvUseItem15) {
        const int32_t held = ask.event - gc::kQ3EvUseItem0;
        if (held == gc::kQ3HoldNone) add(out, "items/use_nothing.wav", kQ3ChanBody);
        if (held == gc::kQ3HoldMedkit) add(out, "items/use_medkit.wav", kQ3ChanBody);
        if (held == gc::kQ3HoldInvulnerability) add(out, "items/invul_activate.wav", kQ3ChanBody);
      }
      break;
  }
}

namespace {

// A weapon's hums: held, firing (none: the held one goes on), and its missile's.
struct HumRow {
  std::string_view held, firing, missile;
  int32_t weapon;
};

constexpr std::string_view kFist = "weapons/melee/fsthum.wav",
                           kFistRun = "weapons/melee/fstrun.wav",
                           kArc = "weapons/lightning/lg_hum.wav",
                           kRoar = "weapons/rocket/rockfly.wav",
                           kFizz = "weapons/plasma/lasfly.wav",
                           kCharge = "weapons/railgun/rg_hum.wav",
                           kGlow = "weapons/bfg/bfg_hum.wav", kFlight = "items/flight.wav",
                           kSpin = "weapons/vulcan/wvulfire.wav",
                           kWindDown = "weapons/vulcan/wvulwind.wav";

constexpr HumRow kHums[] = {
    {{}, kFistRun, {}, gc::kQ3Gauntlet},         {kFist, kArc, {}, gc::kQ3LightningGun},
    {{}, {}, kRoar, gc::kQ3RocketLauncher},      {{}, {}, kFizz, gc::kQ3PlasmaGun},
    {kCharge, {}, {}, gc::kQ3Railgun},           {kGlow, {}, kRoar, gc::kQ3Bfg},
    {kFist, kFistRun, {}, gc::kQ3GrapplingHook}, {{}, kSpin, {}, gc::kQ3Chaingun},
};

constexpr std::string_view kEveryHum[] = {kFist,   kFistRun, kArc,    kRoar, kFizz,
                                          kCharge, kGlow,    kFlight, kSpin};

const HumRow* hum_row(int32_t weapon) {
  for (const HumRow& row : kHums)
    if (row.weapon == weapon) return &row;
  return nullptr;
}

}  // namespace

std::string_view q3_weapon_hum(int32_t weapon, bool firing) {
  const HumRow* row = hum_row(weapon);
  if (row == nullptr) return {};
  return firing && !row->firing.empty() ? row->firing : row->held;
}

std::string_view q3_missile_hum(int32_t weapon) {
  const HumRow* row = hum_row(weapon);
  return row != nullptr ? row->missile : std::string_view{};
}

std::string_view q3_flight_hum() { return kFlight; }

std::string_view q3_wind_down() { return kWindDown; }

std::span<const std::string_view> q3_hums() { return kEveryHum; }

namespace {

// The effects' sounds not yet taken, by thread: a reader on another thread (a server's hot spot
// worker) draws nothing and takes none of the window's.
constexpr size_t kEffectSoundsKept = 16;
thread_local std::vector<Q3EffectSound> effect_sounds;

}  // namespace

void q3_effect_sound(const Q3EffectSound& sound) {
  if (effect_sounds.size() >= kEffectSoundsKept) effect_sounds.erase(effect_sounds.begin());
  effect_sounds.push_back(sound);
}

std::vector<Q3EffectSound> q3_take_effect_sounds() { return std::exchange(effect_sounds, {}); }

}  // namespace shooters_edge::client
