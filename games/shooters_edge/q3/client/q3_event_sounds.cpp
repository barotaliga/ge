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

#include <span>

#include "shooters_edge/q3/defs/q3_defs.hpp"
#include "shooters_edge/q3/defs/q3_items.hpp"

namespace shooters_edge::client {
namespace {

namespace gc = ge::classic;
using From = Q3CueFrom;

struct EventRow {
  int32_t event;
  std::string_view file = {};
  int count = 1;  // the files a `#` picks among
  int channel = kQ3ChanAny;
  From from = From::entity;
};

// In the order a client meets them; an event may have more than one row.
constexpr EventRow kByEvent[] = {
    {gc::kQ3EvFootstep, "player/footsteps/step#.wav", 4, kQ3ChanBody},
    {gc::kQ3EvFootstepMetal, "player/footsteps/clank#.wav", 4, kQ3ChanBody},
    {gc::kQ3EvFootSplash, "player/footsteps/splash#.wav", 4, kQ3ChanBody},
    {gc::kQ3EvFootWade, "player/footsteps/splash#.wav", 4, kQ3ChanBody},
    {gc::kQ3EvSwim, "player/footsteps/splash#.wav", 4, kQ3ChanBody},
    {gc::kQ3EvFallShort, "player/land1.wav"},
    {gc::kQ3EvFallMedium, "*pain100_1.wav", 1, kQ3ChanVoice},
    {gc::kQ3EvFallFar, "*fall1.wav"},
    {gc::kQ3EvJumpPad, "world/jumppad.wav", 1, kQ3ChanVoice, From::place},
    {gc::kQ3EvJumpPad, "*jump1.wav", 1, kQ3ChanVoice},
    {gc::kQ3EvJump, "*jump1.wav", 1, kQ3ChanVoice},
    {gc::kQ3EvTaunt, "*taunt.wav", 1, kQ3ChanVoice},
    {gc::kQ3EvWaterTouch, "player/watr_in.wav"},
    {gc::kQ3EvWaterLeave, "player/watr_out.wav"},
    {gc::kQ3EvWaterUnder, "player/watr_un.wav"},
    {gc::kQ3EvWaterClear, "*gasp.wav"},
    {gc::kQ3EvChangeWeapon, "weapons/change.wav"},
    {gc::kQ3EvItemRespawn, "items/respawn1.wav"},
    {gc::kQ3EvItemPop, "items/respawn1.wav"},
    {gc::kQ3EvPlayerTeleportIn, "world/telein.wav"},
    {gc::kQ3EvPlayerTeleportOut, "world/teleout.wav"},
    {gc::kQ3EvGrenadeBounce, "weapons/grenade/hgrenb#a.wav", 2},
    {gc::kQ3EvDeath1, "*death1.wav", 1, kQ3ChanVoice},
    {gc::kQ3EvDeath2, "*death2.wav", 1, kQ3ChanVoice},
    {gc::kQ3EvDeath3, "*death3.wav", 1, kQ3ChanVoice},
    {gc::kQ3EvPowerupQuad, "items/damage3.wav", 1, kQ3ChanItem},
    {gc::kQ3EvPowerupBattleSuit, "items/protect3.wav", 1, kQ3ChanItem},
    {gc::kQ3EvPowerupRegeneration, "items/regen.wav", 1, kQ3ChanItem},
    {gc::kQ3EvGibPlayer, "player/gibsplt1.wav", 1, kQ3ChanBody},
};

struct WeaponRow {
  int32_t weapon;
  std::string_view shot;  // fired
  int shots = 1;
  std::string_view ends = {};  // where its shot meets a wall
  int ending = 1;
  bool on_players = false;  // the same when it meets a player
};

constexpr WeaponRow kByWeapon[] = {
    {gc::kQ3Gauntlet, "weapons/melee/fstatck.wav"},
    {gc::kQ3Machinegun, "weapons/machinegun/machgf#b.wav", 4, "weapons/machinegun/ric#.wav", 3},
    {gc::kQ3Shotgun, "weapons/shotgun/sshotf1b.wav"},
    {gc::kQ3GrenadeLauncher, "weapons/grenade/grenlf1a.wav", 1, "weapons/rocket/rocklx1a.wav", 1,
     true},
    {gc::kQ3RocketLauncher, "weapons/rocket/rocklf1a.wav", 1, "weapons/rocket/rocklx1a.wav", 1,
     true},
    {gc::kQ3LightningGun, "weapons/lightning/lg_fire.wav", 1, "weapons/lightning/lg_hit#.wav", 3},
    {gc::kQ3Railgun, "weapons/railgun/railgf1a.wav", 1, "weapons/plasma/plasmx1a.wav"},
    {gc::kQ3PlasmaGun, "weapons/plasma/hyprbf1a.wav", 1, "weapons/plasma/plasmx1a.wav"},
    {gc::kQ3Bfg, "weapons/bfg/bfg_fire.wav", 1, "weapons/rocket/rocklx1a.wav"},
    {gc::kQ3GrapplingHook, "weapons/rocket/rocklf1a.wav"},
};

const WeaponRow* weapon_row(int32_t weapon) {
  for (const WeaponRow& row : kByWeapon)
    if (row.weapon == weapon) return &row;
  return nullptr;
}

// `file` with its `#` drawn from 1..`count` by `roll`. The lightning gun's first hit has no
// digit in its name.
std::string drawn(std::string_view file, int count, uint32_t roll) {
  std::string out(file);
  const size_t at = out.find('#');
  if (at == std::string::npos) return out;
  const int pick = 1 + static_cast<int>(roll % static_cast<uint32_t>(count));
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
  const std::span<const gc::Q3Item> items = gc::q3_items();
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

void q3_event_cues(const Q3SoundAsk& ask, std::vector<Q3SoundCue>& out) {
  for (const EventRow& row : kByEvent)
    if (row.event == ask.event)
      add(out, drawn(row.file, row.count, ask.roll), row.channel, row.from);

  const WeaponRow* arm = weapon_row(ask.weapon);
  const auto ends = [&](bool on_player) {
    if (arm != nullptr && (!on_player || arm->on_players))
      add(out, drawn(arm->ends, arm->ending, ask.roll));
  };
  switch (ask.event) {
    case gc::kQ3EvFireWeapon:
      if (ask.quad) add(out, "items/damage3.wav", kQ3ChanItem);
      if (arm != nullptr) add(out, drawn(arm->shot, arm->shots, ask.roll), kQ3ChanWeapon);
      break;
    case gc::kQ3EvMissileHit:
      ends(true);
      break;
    case gc::kQ3EvMissileMiss:
    case gc::kQ3EvMissileMissMetal:
      ends(false);
      break;
    case gc::kQ3EvBulletHitWall:
      arm = weapon_row(gc::kQ3Machinegun);
      ends(false);
      break;
    case gc::kQ3EvRailTrail:
      arm = weapon_row(gc::kQ3Railgun);
      if (ask.parm != kQ3NoWall) ends(false);
      break;
    case gc::kQ3EvItemPickup:
      add(out, pickup_of(ask.parm));
      break;
    case gc::kQ3EvGlobalItemPickup:
      add(out, pickup_of(ask.parm), kQ3ChanAny, From::listener);
      break;
    case gc::kQ3EvPain:
      add(out, std::string(q3_pain_voice(ask.parm)), kQ3ChanVoice);
      break;
    default:
      if (ask.event >= gc::kQ3EvUseItem0 && ask.event <= gc::kQ3EvUseItem15) {
        const int32_t held = ask.event - gc::kQ3EvUseItem0;
        if (held == gc::kQ3HoldNone) add(out, "items/use_nothing.wav", kQ3ChanBody);
        if (held == gc::kQ3HoldMedkit) add(out, "items/use_medkit.wav", kQ3ChanBody);
      }
      break;
  }
}

}  // namespace shooters_edge::client
