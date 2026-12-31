// What a character's script orders of its weapons, its fight and its waiting
// (rtcw_campaign_orders.hpp).
//
// ge:summary Return to Castle Wolfenstein's script orders carried out over the campaign's state
// ge:keywords rtcw cast-script giveweapon takeweapon selectweapon setammo attack noattack wait
// ge:skill shooter
// ge:test tests/rtcw_campaign_orders_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_campaign_orders.hpp"

#include <algorithm>
#include <array>

#include "gen3/angles.hpp"
#include "gen3/text.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_items.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_sp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_anims.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_fight.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_mount.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_campaign_scene.hpp"

namespace shooters_edge::server {

namespace {

using Act = RtcwCastAction;
using rtcw_script_detail::read_whole;

gc::RtcwPlayerState& state_of(const RtcwOrder& o) {
  return o.game.clients[static_cast<size_t>(o.slot)];
}
RtcwArms& arms_of(const RtcwOrder& o) { return o.c.arms[static_cast<size_t>(o.slot)]; }

// The weapon (or the weapon whose rounds) an item of that name is, 0.
int32_t weapon_named(std::string_view name) {
  const int32_t row = gc::rtcw_sp_find_item_by_name(name);
  return row > 0 ? gc::rtcw_sp_items()[static_cast<size_t>(row)].tag : 0;
}

void hold(gc::RtcwPlayerState& ps, int32_t weapon, bool on) {
  constexpr int32_t kBits = 32;
  const auto word = static_cast<uint32_t>(ps.weapons[weapon / kBits]);
  const uint32_t bit = 1U << (weapon % kBits);
  ps.weapons[weapon / kBits] = static_cast<int32_t>(on ? word | bit : word & ~bit);
}

// What comes along with a weapon: a rifle with its scope, a scope with its rifle.
constexpr std::array<std::array<int32_t, 2>, 4> kAlong{{
    {gc::kRtcwWeaponSniperrifle, gc::kRtcwWeaponMauser},
    {gc::kRtcwWeaponFg42, gc::kRtcwWeaponFg42scope},
    {gc::kRtcwWeaponSnooperscope, gc::kRtcwWeaponGarand},
    {gc::kRtcwWeaponGarand, gc::kRtcwWeaponSnooperscope},
}};

bool give(const RtcwOrder& o) {
  int32_t weapon = weapon_named(o.action.text);
  if (weapon == 0) return false;
  gc::RtcwPlayerState& ps = state_of(o);
  if (weapon == gc::kRtcwWeaponColt && rtcw_cast_holds(ps, weapon)) weapon = gc::kRtcwWeaponAkimbo;
  hold(ps, weapon, true);
  for (const auto& [given, along] : kAlong) {
    if (given == weapon) hold(ps, along, true);
  }
  if (weapon == gc::kRtcwWeaponKnife || rtcw_cast_monster_attack(weapon)) {
    ps.ammo[gc::rtcw_sp_ammo_slot(weapon)] = kRtcwEndlessAmmo;
    rtcw_cast_arms_fill(ps, weapon);
  }
  const int32_t cast = o.c.cast_in[static_cast<size_t>(o.slot)];
  if (cast < 0 || !rtcw_cast_holds(ps, gc::kRtcwWeaponMonsterAttack1)) return true;
  RtcwCastSetup& setup = o.c.casts[static_cast<size_t>(cast)].setup;
  if (setup.character == gc::RtcwCastCharacter::kZombie) setup.flags |= gc::kRtcwCastFlameProof;
  return true;
}

bool take(const RtcwOrder& o) {
  gc::RtcwPlayerState& ps = state_of(o);
  if (ge::gen3::same_text(o.action.text, "all")) {
    const gc::RtcwPlayerState none;
    std::copy(std::begin(none.weapons), std::end(none.weapons), std::begin(ps.weapons));
    std::copy(std::begin(none.ammo), std::end(none.ammo), std::begin(ps.ammo));
    std::copy(std::begin(none.ammo_clip), std::end(none.ammo_clip), std::begin(ps.ammo_clip));
    arms_of(o).weapon = 0;
    return true;
  }
  const int32_t weapon = weapon_named(o.action.text);
  if (weapon == 0) return false;
  // of a pair of pistols, taking one leaves the other
  const bool one_of_pair =
      weapon == gc::kRtcwWeaponColt && rtcw_cast_holds(ps, gc::kRtcwWeaponAkimbo);
  hold(ps, one_of_pair ? static_cast<int32_t>(gc::kRtcwWeaponAkimbo) : weapon, false);
  if (weapon == gc::kRtcwWeaponAkimbo) hold(ps, gc::kRtcwWeaponColt, false);
  return true;
}

bool select(const RtcwOrder& o) {
  constexpr int32_t kPlayerWaitMs = 750;  // before the player may fire
  const int32_t weapon = weapon_named(o.action.text);
  if (weapon == 0) return false;
  RtcwArms& arms = arms_of(o);
  arms.weapon = weapon;
  arms.by_script = true;
  gc::RtcwPlayerState& ps = state_of(o);
  ps.weapon = weapon;
  ps.weapon_state = gc::kRtcwSpHandsReady;
  if (o.slot == 0) ps.weapon_time = kPlayerWaitMs;
  return true;
}

// `count` rounds more for `weapon`; none empties it.
void add_rounds(const RtcwOrder& o, int32_t weapon, int32_t count) {
  constexpr int32_t kOver = 50;  // asked for this much past the most, it is endless
  gc::RtcwPlayerState& ps = state_of(o);
  const int32_t kind = gc::rtcw_sp_ammo_slot(weapon);
  int32_t& reserve = ps.ammo[kind];
  if (count == 0) {
    reserve = 0;
    ps.ammo_clip[gc::rtcw_sp_clip_slot(weapon)] = 0;
    return;
  }
  const int32_t most = gc::rtcw_sp_weapon(kind).ammo_most;
  if (count > most + kOver) count = kRtcwEndlessAmmo;
  reserve += count;
  const bool thrown = rtcw_cast_grenade(kind) || kind == gc::kRtcwWeaponDynamite;
  if (thrown) hold(ps, kind, true);
  rtcw_cast_arms_fill(ps, weapon);
  // the player carries these in the weapon alone
  const bool no_pack =
      thrown || kind == gc::kRtcwWeaponTesla || kind == gc::kRtcwWeaponFlamethrower;
  if (o.slot == 0 && no_pack)
    reserve = 0;
  else
    reserve = count >= kRtcwEndlessAmmo ? count : std::min(reserve, most);
  ps.ammo_clip[kind] = std::min(ps.ammo_clip[kind], gc::rtcw_sp_weapon(kind).clip_most);
}

void set_clip(const RtcwOrder& o, int32_t weapon, int32_t count) {
  gc::RtcwPlayerState& ps = state_of(o);
  const int32_t most = gc::rtcw_sp_weapon(weapon).clip_most;
  if (count <= most) {
    ps.ammo_clip[weapon] = count;
    return;
  }
  ps.ammo[gc::rtcw_sp_ammo_slot(weapon)] += count - most;
  ps.ammo_clip[gc::rtcw_sp_clip_slot(weapon)] = most;
}

// `setammo` and `setclip`: held for good on a name no item has.
bool rounds(const RtcwOrder& o, bool clip, std::string& fault) {
  if (o.action.words.size() < 2) {
    fault = "must name a weapon and a count";
    return true;
  }
  const int32_t weapon = weapon_named(o.action.words[0]);
  if (weapon == 0) return false;
  const int32_t count = read_whole(o.action.words[1]);
  if (clip)
    set_clip(o, weapon, count);
  else
    add_rounds(o, weapon, count);
  return true;
}

void attack(const RtcwOrder& o, std::string& fault) {
  RtcwMood& m = o.c.moods[static_cast<size_t>(o.slot)];
  m.script_hold_fire_until = 0;
  m.script_target = -1;
  if (o.action.text.empty()) return;
  const int32_t at = rtcw_campaign_cast_named(o.game, o.c, o.action.text);
  if (at < 0) {
    fault = "no character is named " + o.action.text;
    return;
  }
  m.script_target = m.enemy = at;
}

// `wait`'s words.
struct Wait {
  int32_t for_ms = 0;
  bool forever = false;
  bool ranged = false;
  float range = 0;
  std::string_view faces;
};

bool letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

Wait read_wait(const RtcwScriptAction& a) {
  Wait w;
  w.forever = ge::gen3::same_text(a.words[0], "forever");
  if (!w.forever) w.for_ms = read_whole(a.words[0]);
  size_t next = 1;
  if (next < a.words.size() && !letter(a.words[next][0])) {
    w.ranged = true;
    w.range = ge::gen3::read_float(a.words[next++]);
  }
  if (next < a.words.size()) w.faces = a.words[next];
  return w;
}

// Where a wait with a range lets its character be.
void keep_to_place(const RtcwOrder& o, float range) {
  constexpr int32_t kStandMs = 200, kBackMs = 600;
  constexpr float kThere = 32, kFar = 64;
  RtcwHold& h = o.c.holds[static_cast<size_t>(o.slot)];
  const int32_t now = o.game.level_time;
  const int32_t cast = o.c.cast_in[static_cast<size_t>(o.slot)];
  if (o.ear == nullptr || cast < 0) return;
  const RtcwThinker t{o.game, o.c, o.c.casts[static_cast<size_t>(cast)], o.slot, *o.ear};
  const bool going_back = h.back_until > now;
  if (h.back_until < now && rtcw_campaign_holds_ground(t)) h.still_until = now + kStandMs;
  const float off = sh::length(t.origin() - h.at);
  if (t.ps().legs_timer != 0 || off <= (going_back ? std::min(kThere, range) : range)) return;
  h.still_until = 0;
  h.goes_back = true;
  if (off > kFar) h.back_until = now + kBackMs;
}

bool wait(const RtcwOrder& o, std::string& fault) {
  if (o.action.words.empty()) {
    fault = "must have a duration";
    return true;
  }
  constexpr int32_t kForeverMs = 10000;  // stands so long at a time
  if (o.c.dangers[static_cast<size_t>(o.slot)].until > o.game.level_time) {
    o.c.holds[static_cast<size_t>(o.slot)].still_until = 0;  // it may run from its danger
    return false;
  }
  const Wait w = read_wait(o.action);
  const int32_t now = o.game.level_time;
  const int32_t began = o.script.status.run.changed_ms;
  const bool over = !w.forever && began + w.for_ms < now;
  if (o.slot == 0) return over;
  RtcwHold& h = o.c.holds[static_cast<size_t>(o.slot)];
  const float* at = state_of(o).origin;
  const sh::Vec3f here{at[0], at[1], at[2]};
  if ((o.script.status.flags & kRtcwScriptFirstCall) != 0) h.at = here;
  if (w.ranged && w.range == 0)
    h.still_until = w.forever ? now + kForeverMs : began + w.for_ms;
  else if (w.range > 0)
    keep_to_place(o, w.range);
  if (w.faces.empty()) return over;
  const int32_t to = rtcw_campaign_named(o.game, o.c, w.faces);
  if (to < 0) {
    fault = "nothing is named " + std::string(w.faces);
    return true;
  }
  sh::Vec3f way = o.game.ents[static_cast<size_t>(to)].r.origin - here;
  sh::normalize(way);
  o.c.drives[static_cast<size_t>(o.slot)].ideal = ge::gen3::to_angles(way);
  return over;
}

}  // namespace

int32_t rtcw_campaign_cast_named(const RtcwGame& game, const RtcwCampaign& c,
                                 std::string_view name) {
  if (name == "player") return game.ents[0].s.type == gc::kRtcwTypePlayer ? 0 : -1;
  for (int32_t slot = 1; slot < kRtcwWatchSlots; ++slot) {
    const int32_t at = c.cast_in[static_cast<size_t>(slot)];
    if (at >= 0 && c.casts[static_cast<size_t>(at)].name == name) return slot;
  }
  return -1;
}

std::string_view rtcw_campaign_target_name(const RtcwGame& game, const RtcwCampaign& c,
                                           int32_t number) {
  if (number >= kRtcwWatchSlots) return game.sp[static_cast<size_t>(number)].target_name;
  const int32_t at = number > 0 ? c.cast_in[static_cast<size_t>(number)] : -1;
  return at >= 0 ? std::string_view(c.casts[static_cast<size_t>(at)].target_name) : "";
}

int32_t rtcw_campaign_named(const RtcwGame& game, const RtcwCampaign& c, std::string_view name) {
  const auto count = static_cast<int32_t>(game.sp.size());
  for (int32_t n = 1; n < count; ++n) {
    if (ge::gen3::same_text(rtcw_campaign_target_name(game, c, n), name)) return n;
  }
  return rtcw_campaign_cast_named(game, c, name);
}

bool rtcw_campaign_order(const RtcwOrder& o, bool& done, std::string& fault) {
  RtcwMood& m = o.c.moods[static_cast<size_t>(o.slot)];
  const std::vector<std::string>& words = o.action.words;
  const int32_t until = o.game.level_time + (words.empty() ? 0 : read_whole(words[0]));
  done = true;
  const auto named = [&](bool known) {
    if (!known) fault = "no weapon is named " + o.action.text;
  };
  switch (static_cast<Act>(o.action.op)) {
    case Act::kWait:
      done = wait(o, fault);
      return true;
    case Act::kAttack:
      attack(o, fault);
      return true;
    case Act::kNoAttack:
    case Act::kNoSight:
      if (words.empty()) fault = "must have a duration";
      (static_cast<Act>(o.action.op) == Act::kNoSight ? m.script_blind_until
                                                      : m.script_hold_fire_until) = until;
      return true;
    case Act::kSight:
      m.script_blind_until = 0;
      return true;
    case Act::kGiveWeapon:
      named(give(o));
      return true;
    case Act::kTakeWeapon:
      named(take(o));
      return true;
    case Act::kSelectWeapon:
      named(select(o));
      return true;
    case Act::kSetAmmo:
    case Act::kSetClip:
      done = rounds(o, static_cast<Act>(o.action.op) == Act::kSetClip, fault);
      return true;
    default:
      return rtcw_campaign_anim_order(o, done, fault) ||
             rtcw_campaign_scene_order(o, done, fault) || rtcw_campaign_mount_order(o, done, fault);
  }
}

}  // namespace shooters_edge::server
