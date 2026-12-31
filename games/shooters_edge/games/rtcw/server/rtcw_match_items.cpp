// Return to Castle Wolfenstein's multiplayer packs, dropped guns and objective
// (rtcw_match_items.hpp).
//
// ge:summary Return to Castle Wolfenstein's packs thrown, guns let go, the objective carried off
// ge:keywords rtcw match medic-pack ammo-pack drop-weapon objective stolen returned charge-bar
// ge:skill shooter
// ge:test tests/rtcw_match_items_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_match_items.hpp"
#include "shooters_edge/classic/match_log.hpp"

#include <algorithm>
#include <limits>
#include <string>
#include <utility>

#include "gen3/contents.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_pickup.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_missiles.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_harm.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_match_log.hpp"

namespace shooters_edge::server {

namespace g3 = ge::gen3;

namespace {

constexpr int32_t kLiesMs = 30000;  // how long something let go is there for the taking
constexpr int32_t kSinksMs = 1200;  // and how long a pack takes to sink after that
constexpr float kHalf = 10;

gc::RtcwPlayerState& state_of(RtcwGameRules& r, int32_t slot) {
  return r.game.clients[size_t(slot)];
}

bool holds(const gc::RtcwPlayerState& ps, int32_t weapon) {
  return (uint32_t(ps.weapons[weapon / 32]) >> (weapon % 32) & 1U) != 0;
}

void let_go_of(gc::RtcwPlayerState& ps, int32_t weapon) {
  int32_t& word = ps.weapons[weapon / 32];
  word = int32_t(uint32_t(word) & ~(1U << (weapon % 32)));
}

int32_t& clip_of(gc::RtcwPlayerState& ps, int32_t weapon) {
  return ps.ammo_clip[gc::rtcw_mp_weapon(weapon).clip_of];
}

// `item` tossed a little ahead of the player, and `lift` up. It starts this side of any wall.
RtcwEnt& toss_ahead(RtcwGameRules& r, int32_t slot, int32_t item, float lift, int32_t count,
                    int32_t lies_ms) {
  constexpr float kSteepest = 30, kOut = 64, kSpeed = 75;
  const gc::RtcwPlayerState& ps = state_of(r, slot);
  const float pitch = std::clamp(ps.view_angles[0], -kSteepest, kSteepest);
  const sh::Vec3f way = sh::angle_vectors({pitch, ps.view_angles[1], ps.view_angles[2]}).forward;
  const sh::Vec3f body{ps.origin[0], ps.origin[1], ps.origin[2]};
  const int32_t half = ps.view_height / 2;
  const auto half_up = float(half);
  const RtcwTrace room = g3::space_trace(
      r.space, r.game.ents.data(), body, {-kHalf, -kHalf, 0}, {kHalf, kHalf, 2 * kHalf},
      body + way * kOut + sh::Vec3f{0, 0, half_up}, slot, gc::kRtcwMaskSolid);
  return rtcw_item_toss(r, {.item = item,
                            .by = slot,
                            .from = room.end,
                            .way = way * kSpeed + sh::Vec3f{0, 0, lift},
                            .count = count,
                            .gone_ms = r.game.level_time + lies_ms});
}

bool is_pack(int32_t item) {
  return item == gc::rtcw_mp_find_item("item_health") ||
         item == gc::rtcw_mp_find_weapon_item(gc::kRtcwMpWeaponAmmo);
}

std::string_view side_word(int32_t team) { return team == kRtcwTeamAxis ? "Axis" : "Allies"; }

// Whose objective an item is.
int32_t side_of(const gc::RtcwSpItem& item) {
  return item.tag == gc::kRtcwMpPowerRedflag ? kRtcwTeamAxis : kRtcwTeamAllies;
}

// An objective is where the map put it again, and the map's script hears of it.
void home_again(RtcwGameRules& r, int32_t home, int32_t team) {
  if (home >= 0) rtcw_item_use(r, home);
  r.match.calls.push_back(
      {"game_manager", team == kRtcwTeamAxis ? "axis_object_returned" : "allied_object_returned"});
}

// An objective changed hands. True: it was a player's own side's, and is home.
bool objective_taken(RtcwGameRules& r, const RtcwItemOut& item, int32_t slot) {
  constexpr int32_t kStolen = 10, kSecured = 10;
  const gc::RtcwSpItem& row = gc::rtcw_mp_items()[size_t(item.item)];
  const int32_t team = r.seats[size_t(slot)].team;
  const bool axis = team == kRtcwTeamAxis;
  const int32_t home = item.dropped ? item.home : item.entity;
  const std::string words = home >= 0 ? r.game.sp[size_t(home)].message : std::string();
  const sh::Vec3f at = r.game.ents[size_t(slot)].r.origin;
  if (team == side_of(row)) {
    if (!item.dropped) return true;  // where it belongs
    rtcw_match_score(r, slot, kSecured);
    rtcw_match_hears(r, at, team,
                     axis ? "sound/multiplayer/axis/g-objective_secure.wav"
                          : "sound/multiplayer/allies/a-objective_secure.wav");
    r.out.push_back(
        {-1, "cp \"" + std::string(side_word(team)) + " have returned " + words + "!\n\" 2"});
    rtcw_item_away(r, item.entity);
    if (RtcwItemOut* lies = rtcw_item_at(r, item.entity)) lies->home = -1;
    home_again(r, home, team);
    return true;
  }
  rtcw_match_score(r, slot, kStolen);
  rtcw_match_hears(r, at, team,
                   axis ? "sound/multiplayer/axis/g-objective_taken.wav"
                        : "sound/multiplayer/allies/a-objective_taken.wav");
  r.out.push_back(
      {-1, "cp \"" + std::string(side_word(team)) + " have stolen " + words + "!\n\" 2"});
  r.match.calls.push_back({"game_manager", axis ? "allied_object_stolen" : "axis_object_stolen"});
  state_of(r, slot).powerups[row.tag] = std::numeric_limits<int32_t>::max();
  r.match.players[size_t(slot)].carries = home;
  if (home >= 0) r.game.ents[size_t(slot)].s.other_entity2 = r.game.ents[size_t(home)].s.model2;
  if (RtcwItemOut* lies = rtcw_item_at(r, item.entity)) lies->home = -1;
  return false;
}

// The one who threw a pack scores as teammates of other classes take them: for the first one, and
// then for every so many more.
void giver_thanked(RtcwGameRules& r, const RtcwItemOut& item, int32_t slot) {
  if (item.by < 0 || item.by >= int32_t(r.seats.size()) || !is_pack(item.item)) return;
  RtcwMatchPlayer& giver = r.match.players[size_t(item.by)];
  const bool health = gc::rtcw_mp_items()[size_t(item.item)].kind == gc::kRtcwItemHealth;
  const int32_t gives = health ? gc::kRtcwMpMedic : gc::kRtcwMpLieutenant;
  if (r.seats[size_t(item.by)].team != r.seats[size_t(slot)].team || giver.play_as != gives ||
      r.match.players[size_t(slot)].play_as == gives)
    return;
  constexpr int32_t kHealthPacks = 4, kAmmoPacks = 3;
  if (giver.packs++ % (health ? kHealthPacks : kAmmoPacks) == 0) rtcw_match_score(r, item.by, 1);
}

}  // namespace

bool rtcw_match_throw_pack(RtcwGameRules& r, int32_t slot) {
  constexpr float kLift = 50, kLiftBy = 25;
  gc::RtcwPlayerState& ps = state_of(r, slot);
  const bool health = ps.weapon == gc::kRtcwMpWeaponMedkit;
  if (!health && ps.weapon != gc::kRtcwMpWeaponAmmo) return false;
  const int32_t full = health ? r.set.medic_charge_ms : r.set.lieutenant_charge_ms;
  const int32_t now = r.game.level_time;
  if (now - ps.class_weapon_time < full / 4) return true;
  ps.class_weapon_time = std::max(ps.class_weapon_time, now - full) + full / 4;
  const float lift = kLift + float(ge::core::range(r.dice, -1, 1)) * kLiftBy;
  toss_ahead(r, slot,
             health ? gc::rtcw_mp_find_item("item_health")
                    : gc::rtcw_mp_find_weapon_item(gc::kRtcwMpWeaponAmmo),
             lift, 0, kLiesMs + kSinksMs);
  return true;
}

void rtcw_match_drop_button(RtcwGameRules& r, int32_t slot, bool down) {
  constexpr float kLift = 50, kLiftBy = 35;
  RtcwMatchPlayer& f = r.match.players[size_t(slot)];
  if (!down || f.let_go) {
    f.let_go = down;
    return;
  }
  f.let_go = true;
  gc::RtcwPlayerState& ps = state_of(r, slot);
  if (f.play_as != gc::kRtcwMpSoldier && f.play_as != gc::kRtcwMpLieutenant) return;
  const int32_t gun = gc::rtcw_mp_gun_held(ps);
  if (gun == 0) return;
  const float lift = kLift + float(ge::core::next(r.dice)) * kLiftBy;
  toss_ahead(r, slot, gc::rtcw_mp_find_weapon_item(gun), lift, std::exchange(clip_of(ps, gun), 0),
             kLiesMs);
  let_go_of(ps, gun);
  if (gun == gc::kRtcwMpWeaponMauser) let_go_of(ps, gc::kRtcwMpWeaponSniperrifle);
  if (ps.weapon == gun) ps.weapon = 0;
  gc::rtcw_add_event(ps, gc::kRtcwMpEventNoAmmo, 0);
}

void rtcw_match_leave_gun(RtcwGameRules& r, int32_t slot) {
  constexpr float kAhead = 150, kUp = 200, kUpBy = 50;
  gc::RtcwPlayerState& ps = state_of(r, slot);
  const int32_t gun = std::exchange(r.match.players[size_t(slot)].held, 0);
  const int32_t item = gun > 0 ? gc::rtcw_mp_find_weapon_item(gun) : 0;
  if (item == 0 || !holds(ps, gun) || ps.ammo[gc::rtcw_mp_weapon(gun).ammo_of] == 0) return;
  if (gun == gc::kRtcwMpWeaponFlamethrower || gun == gc::kRtcwMpWeaponGarand ||
      gun == gc::kRtcwMpWeaponMauser || gun == gc::kRtcwMpWeaponVenom)
    return;
  const RtcwEnt& body = r.game.ents[size_t(slot)];
  const int32_t in = g3::space_point_contents(r.space, r.game.ents.data(), body.r.origin, -1);
  if ((uint32_t(in) & g3::kContentsNoDrop) != 0) return;
  sh::Vec3f way = sh::angle_vectors({0, ps.view_angles[1], 0}).forward * kAhead;
  way.z += kUp + float(ge::core::range(r.dice, -1, 1)) * kUpBy;
  const float(&at)[3] = body.s.pos.base;
  rtcw_item_toss(r, {.item = item,
                     .by = slot,
                     .from = {at[0], at[1], at[2]},
                     .way = way,
                     .count = clip_of(ps, gun),
                     .gone_ms = r.game.level_time + kLiesMs});
}

void rtcw_match_let_go(RtcwGameRules& r, int32_t slot) {
  constexpr float kAside = 20, kUp = 10;
  gc::RtcwPlayerState& ps = state_of(r, slot);
  int32_t item = 0;
  if (std::exchange(ps.powerups[gc::kRtcwMpPowerRedflag], 0) != 0)
    item = gc::rtcw_mp_find_item("team_CTF_redflag");
  if (std::exchange(ps.powerups[gc::kRtcwMpPowerBlueflag], 0) != 0)
    item = gc::rtcw_mp_find_item("team_CTF_blueflag");
  if (item == 0) return;
  RtcwEnt& body = r.game.ents[size_t(slot)];
  const auto aside = [&] { return float(ge::core::range(r.dice, -1, 1)) * kAside; };
  const float x = aside(), y = aside();
  const float up = kUp + float(ge::core::next(r.dice)) * kUp;
  const int32_t model = std::exchange(body.s.other_entity2, 0);
  RtcwEnt& lies = rtcw_item_toss(r, {.item = item,
                                     .by = slot,
                                     .from = body.r.origin,
                                     .way = {x, y, up},
                                     .gone_ms = r.game.level_time + kLiesMs});
  lies.s.model2 = model;
  rtcw_item_at(r, lies.s.number)->home = std::exchange(r.match.players[size_t(slot)].carries, -1);
}

bool rtcw_match_item_taken(RtcwGameRules& r, const RtcwItemOut& item, int32_t slot) {
  rtcw_match_logs(r, gc::log_item(slot, gc::rtcw_mp_items()[size_t(item.item)].class_name));
  if (gc::rtcw_mp_items()[size_t(item.item)].kind == gc::kRtcwItemTeam)
    return objective_taken(r, item, slot);
  giver_thanked(r, item, slot);
  return false;
}

void rtcw_match_item_lost(RtcwGameRules& r, const RtcwItemOut& item) {
  if (r.game.single() || item.home < 0) return;
  const int32_t team = side_of(gc::rtcw_mp_items()[size_t(item.item)]);
  r.out.push_back(
      {-1, "cp \"" + std::string(side_word(team)) + " have returned the objective!\" 2"});
  home_again(r, item.home, team);
}

void rtcw_match_items_frame(RtcwGameRules& r) {
  constexpr float kSinksBy = 0.5f;
  for (const RtcwItemOut& i : r.items.all) {
    if (!i.dropped || !i.there || !is_pack(i.item)) continue;
    if (r.game.level_time < i.gone_ms - kSinksMs) continue;
    RtcwEnt& e = r.game.ents[size_t(i.entity)];
    e.r.contents = 0;
    e.s.pos.base[2] -= kSinksBy;
  }
}

bool rtcw_match_objective_guarded(RtcwGameRules& r, int32_t victim, int32_t killer) {
  constexpr int32_t kCarrier = 10, kKeeper = 5;
  constexpr float kNear = 400;
  const int32_t team = r.seats[size_t(killer)].team;
  const int32_t own = team == kRtcwTeamAxis ? gc::kRtcwMpPowerRedflag : gc::kRtcwMpPowerBlueflag;
  if (state_of(r, victim).powerups[own] != 0) {
    rtcw_match_score(r, killer, kCarrier);
    return true;
  }
  const auto kept = std::ranges::find_if(r.items.all, [&](const RtcwItemOut& i) {
    const gc::RtcwSpItem& row = gc::rtcw_mp_items()[size_t(i.item)];
    return !i.dropped && row.kind == gc::kRtcwItemTeam && side_of(row) == team;
  });
  if (kept == r.items.all.end()) return false;
  const sh::Vec3f lies = r.game.ents[size_t(kept->entity)].r.origin;
  for (const int32_t who : {victim, killer}) {
    const float(&o)[3] = state_of(r, who).origin;
    const sh::Vec3f at{o[0], o[1], o[2]};
    if (sh::length(at - lies) >= kNear && !rtcw_open_between(r, at, kept->entity)) continue;
    rtcw_match_score(r, killer, kKeeper);
    return true;
  }
  return false;
}

}  // namespace shooters_edge::server
