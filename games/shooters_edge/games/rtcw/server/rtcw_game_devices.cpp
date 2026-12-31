// Return to Castle Wolfenstein's things a map sets going (rtcw_game_devices.hpp).
//
// ge:summary Return to Castle Wolfenstein's turning brushes, wall rockets, things hung on movers
// ge:keywords rtcw func_rotating shooter_rocket misc_tagemitter misc_firetrails spin stray
// ge:keywords shooter_mortar mortar
// ge:skill shooter
// ge:test tests/rtcw_game_devices_test.cpp
#include "shooters_edge/games/rtcw/server/rtcw_game_devices.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string>

#include "core/libm/libm.hpp"
#include "gen3/oob.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_charges.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_hands.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_shots.hpp"
#include "shooters_edge/games/rtcw/defs/rtcw_mp_weapons.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_missiles.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_rules.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_game_switches.hpp"
#include "shooters_edge/games/rtcw/server/rtcw_script_mover.hpp"

namespace shooters_edge::server {

namespace g3 = ge::gen3;

namespace {

constexpr int32_t kAimMs = 500, kHangMs = 100;

RtcwEnt& ent_of(RtcwGameRules& r, int32_t entity) { return r.game.ents[size_t(entity)]; }

// The way `e` spins, or is to once used: it turns as the map says about one axis.
void spin(RtcwGameRules& r, const RtcwSpEntity& e) {
  constexpr int32_t kRolls = 4, kPitches = 8;
  constexpr float kUsual = 100;
  int axis = 1;
  if ((e.spawnflags & kRolls) != 0)
    axis = 2;
  else if ((e.spawnflags & kPitches) != 0)
    axis = 0;
  ent_of(r, e.number).s.apos.delta[axis] = e.speed != 0 ? e.speed : kUsual;
}

// Any way square to `way`: across the axis it leans on least.
sh::Vec3f square_to(sh::Vec3f way) {
  const sh::Vec3f size{std::fabs(way.x), std::fabs(way.y), std::fabs(way.z)};
  sh::Vec3f axis{0, 0, 1};
  if (size.x <= size.y && size.x <= size.z)
    axis = {1, 0, 0};
  else if (size.y <= size.z)
    axis = {0, 1, 0};
  sh::Vec3f out = axis - way * sh::dot(axis, way);
  sh::normalize(out);
  return out;
}

const gc::RtcwCharge& mortar_of(const RtcwGameRules& r) {
  return r.game.single() ? *gc::rtcw_sp_charge(gc::kRtcwWeaponMortar)
                         : *gc::rtcw_mp_charge(gc::kRtcwMpWeaponMortar);
}

// The direction `way`, off by a chance of up to `random` degrees (0: one) each way.
sh::Vec3f strayed(RtcwGameRules& r, sh::Vec3f way, float random) {
  const float stray =
      float(ge::core::libm::sin(std::numbers::pi_v<float> * (random != 0 ? random : 1) / 180));
  const sh::Vec3f up = square_to(way);
  way = way + up * (float(ge::core::range(r.dice, -1, 1)) * stray);
  way = way + sh::cross(up, way) * (float(ge::core::range(r.dice, -1, 1)) * stray);
  sh::normalize(way);
  return way;
}

void fire(RtcwGameRules& r, const RtcwDevice& d) {
  const RtcwSpEntity& e = r.game.sp[size_t(d.entity)];
  RtcwEnt& ent = ent_of(r, d.entity);
  const sh::Vec3f from{ent.s.origin[0], ent.s.origin[1], ent.s.origin[2]};
  sh::Vec3f way = sh::angle_vectors({e.angles[0], e.angles[1], e.angles[2]}).forward;
  if (d.mark >= 0) {
    way = ent_of(r, d.mark).r.origin - from;
    sh::normalize(way);
  }
  way = strayed(r, way, e.random);
  rtcw_launch_from(r, d.entity, from, way, *gc::rtcw_sp_charge(gc::kRtcwWeaponPanzerfaust));
  rtcw_tell_on(r, ent, gc::kRtcwSpEventFire, 0);
}

// A mortar's round, lobbed to peak at the thing it names; with smoke and a flash when the map asks.
void lob(RtcwGameRules& r, const RtcwDevice& d) {
  const RtcwSpEntity& e = r.game.sp[size_t(d.entity)];
  RtcwEnt& ent = ent_of(r, d.entity);
  sh::Vec3f speed;
  if (!rtcw_throw_to(r, d.entity, speed)) return;
  const sh::Vec3f from{ent.s.origin[0], ent.s.origin[1], ent.s.origin[2]};
  if (e.spawnflags != 0) {
    RtcwEnt& fired = rtcw_tell(r, from, kRtcwSpEventMortar);
    std::copy_n(ent.s.origin, 3, fired.s.origin);
    fired.s.density = e.spawnflags;
  }
  const float fast = sh::normalize(speed);
  rtcw_lob_from(r, d.entity, from, strayed(r, speed, e.random) * fast, mortar_of(r));
  rtcw_tell_on(r, ent, gc::kRtcwSpEventFire, 0);
}

// The first thing that goes by `name`, -1 when nothing does.
int32_t first_named(const RtcwGameRules& r, std::string_view name) {
  if (name.empty()) return -1;
  for (const RtcwSpEntity& e : r.game.sp)
    if (e.number >= 0 && g3::same_word(e.target_name, name)) return e.number;
  return -1;
}

int32_t any_named(RtcwGameRules& r, std::string_view name) {
  std::vector<int32_t> named;
  if (!name.empty())
    for (const RtcwSpEntity& e : r.game.sp)
      if (e.number >= 0 && g3::same_word(e.target_name, name)) named.push_back(e.number);
  return named.empty() ? -1 : named[ge::core::pick_index(r.dice, named.size())];
}

// `entity` hung on the point `tag` of `on`.
void hang(RtcwGameRules& r, int32_t entity, int32_t on, std::string_view tag) {
  RtcwEnt& e = ent_of(r, entity);
  rtcw_file_number(r, kRtcwSpTextAttached,
                   std::to_string(entity) + ' ' + std::to_string(on) + ' ' + std::string(tag),
                   kRtcwMostAttached);
  e.s.flags |= kRtcwFlagAttached;
  e.s.apos = {};
  e.r.angles = {};
  std::fill(std::begin(e.s.angles), std::end(e.s.angles), 0.0f);
}

void light_trail(RtcwGameRules& r, const RtcwDevice& d) {
  RtcwEnt& e = ent_of(r, d.entity);
  hang(r, d.entity, d.mark, d.hangs_on == 1 ? "tag_engine1" : "tag_engine2");
  e.s.type = rtcw_type_of(r, kRtcwTypeFireTrail);
  e.s.model = rtcw_file_number(r, kRtcwSpTextModels, "models/ammo/rocket/rocket.md3");
  g3::space_link(r.space, e);
}

void look_up(RtcwGameRules& r, size_t at) {
  RtcwDevice& d = r.devices[at];
  const RtcwSpEntity e = r.game.sp[size_t(d.entity)];
  d.due_ms = -1;
  if (d.kind == kRtcwSpawnShooterRocket) {
    d.mark = any_named(r, e.target);
    return;
  }
  d.mark = first_named(r, e.target);
  if (d.mark < 0) return;
  if (d.kind == kRtcwSpawnMiscTagemitter)
    return hang(r, d.entity, d.mark, rtcw_sp_spawn_value(e.pairs, "tag"));
  d.hangs_on = 1;
  light_trail(r, d);
  // The other engine's goes by the same name, so one use answers for both.
  RtcwDevice other{
      .entity = rtcw_borrow(r).s.number, .kind = d.kind, .mark = d.mark, .hangs_on = 2};
  RtcwSpEntity& twin = r.game.sp[size_t(other.entity)];
  twin.number = other.entity;
  twin.spawn = e.spawn;
  twin.target_name = e.target_name;
  light_trail(r, other);
  r.devices.push_back(other);
}

// Where the server thinks a hanging thing is: with the mover it is on, near enough.
void go_along(RtcwGameRules& r, int32_t entity, int32_t on) {
  RtcwEnt& e = ent_of(r, entity);
  float at[3];
  rtcw_path_at(ent_of(r, on).s.pos, r.game.level_time, at);
  e.s.pos = {};
  std::copy_n(at, 3, e.s.pos.base);
  std::copy_n(at, 3, e.s.origin);
  e.r.origin = {at[0], at[1], at[2]};
  if (e.r.linked) g3::space_link(r.space, e);
}

}  // namespace

bool rtcw_device_spawn(RtcwGameRules& r, const RtcwSpEntity& e) {
  RtcwEnt& ent = ent_of(r, e.number);
  RtcwDevice d{.entity = e.number, .kind = e.spawn};
  switch (e.spawn) {
    case kRtcwSpawnFuncRotating: {
      constexpr int32_t kStarts = 1, kHidden = 2;
      ent.s.apos.kind = gc::kRtcwTrLinear;
      if ((e.spawnflags & kStarts) != 0) spin(r, e);
      if ((e.spawnflags & kHidden) != 0) g3::space_unlink(r.space, ent);
      break;
    }
    case kRtcwSpawnShooterRocket:
      ent.s.weapon = gc::kRtcwWeaponPanzerfaust;
      if (!e.target.empty()) d.due_ms = r.game.level_time + kAimMs;
      g3::space_link(r.space, ent);
      break;
    case kRtcwSpawnShooterMortar:
      ent.s.weapon = mortar_of(r).weapon;
      g3::space_link(r.space, ent);
      break;
    case kRtcwSpawnMiscTagemitter:
    case kRtcwSpawnMiscFiretrails:
      d.due_ms = r.game.level_time + kHangMs;
      break;
    default:
      return false;
  }
  r.devices.push_back(d);
  return true;
}

bool rtcw_device_use(RtcwGameRules& r, int32_t entity) {
  const auto d = std::ranges::find(r.devices, entity, &RtcwDevice::entity);
  if (d == r.devices.end()) return false;
  RtcwEnt& e = ent_of(r, entity);
  switch (d->kind) {
    case kRtcwSpawnFuncRotating:
      spin(r, r.game.sp[size_t(entity)]);
      g3::space_link(r.space, e);
      break;
    case kRtcwSpawnShooterRocket:
      fire(r, *d);
      break;
    case kRtcwSpawnShooterMortar:
      lob(r, *d);
      break;
    default:
      // Before it hangs anywhere there is nothing to turn on.
      if (d->mark < 0) break;
      if (e.s.type != 0)
        e.s.type = 0;
      else
        e.s.type = rtcw_type_of(
            r, d->kind == kRtcwSpawnMiscTagemitter ? kRtcwTypeEmitter : kRtcwTypeFireTrail);
      g3::space_link(r.space, e);
      break;
  }
  return true;
}

void rtcw_hang(RtcwGameRules& r, int32_t entity, int32_t on, std::string_view tag) {
  std::erase_if(r.hung, [&](const RtcwHung& h) { return h.entity == entity; });
  hang(r, entity, on, tag);
  r.hung.push_back({entity, on});
}

void rtcw_devices_frame(RtcwGameRules& r) {
  for (const RtcwHung& h : r.hung) go_along(r, h.entity, h.on);
  // Looking one up may add its twin.
  for (size_t n = 0; n < r.devices.size(); ++n) {
    if (r.devices[n].due_ms >= 0 && r.game.level_time >= r.devices[n].due_ms) look_up(r, n);
    const RtcwDevice& d = r.devices[n];
    if (d.kind == kRtcwSpawnShooterRocket || d.kind == kRtcwSpawnShooterMortar)
      rtcw_hush(r, ent_of(r, d.entity));
    else if (d.kind != kRtcwSpawnFuncRotating && d.mark >= 0)
      go_along(r, d.entity, d.mark);
  }
}

}  // namespace shooters_edge::server
