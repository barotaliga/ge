// The player's view of the listen server (view.hpp).
//
// ge:summary The HUD's status and the camera's subject read off the listen server
// ge:keywords status_of subject_of engine_point engine_heading engine_pitch
// ge:skill shooter camera ui
// ge:test tests/shooters_edge_listen_test.cpp
#include "shooters_edge/client/view/view.hpp"

#include "shooters_edge/client/module/client_module.hpp"

#include <algorithm>
#include <cmath>

#include "bsp/map.hpp"
#include "quakec/file.hpp"
#include "quakec/vm.hpp"
#include "shooter/brush_hull.hpp"
#include "shooter/hull.hpp"

namespace shooters_edge::client {

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kDeg = kPi / 180;

// The mod's weapon bits (games/shooters_edge/games/q1/server/rules_common_decl.hpp's W_*) as the
// HUD's weapons, in its order.
constexpr int kWeaponBits[hud::kGuns] = {1, 2, 4, 8, 16, 32, 64};
constexpr int kBlade = 4096;
constexpr int kArmour1 = 8192, kArmour2 = 16384, kArmour3 = 32768;
// The items every Quake program numbers alike, for one that names none (our own rules are C++, and
// a mod's constants are often stripped).
constexpr int kKeySilver = 131072, kKeyGold = 262144, kCloak = 524288, kShield = 1048576,
              kSuit = 2097152, kDamage = 4194304;

// The seconds left of a powerup the mod marks held by `bit` and runs out at its `field`.
double power_left(const Listen& l, int items, int bit, const char* field) {
  if ((items & bit) == 0) return 0;
  const double now = l.server ? l.server->sv.time : 0;
  const double left = static_cast<double>(field_named(l, 1, field)) - now;
  return left > 0 ? left : 1e-3;  // held: never shown as not held while the bit is set
}

int bits(float f) { return f > 0 ? static_cast<int>(f) : 0; }

// An item's bit as the running program names it (its constant `IT_...`), else `fallback`: the
// campaign's program carries its own table, our own rules the bits every Quake program shares.
int item_bit(const Listen& l, const char* name, int fallback) {
  bool found = false;
  const float v = global_named(l, name, &found);
  return found ? bits(v) : fallback;
}

}  // namespace

ge::camera::Vec3 engine_point(sh::Vec3f p) {
  const float f[3] = {p.x, p.y, p.z};
  double e[3];
  ge::bsp::to_engine(f, e);
  return {e[0], e[1], e[2]};
}

double engine_heading(float yaw_deg) { return kPi / 2 - static_cast<double>(yaw_deg) * kDeg; }

double engine_pitch(float pitch_deg) { return -static_cast<double>(pitch_deg) * kDeg; }

hud::Status status_of(const Listen& l, double t) {
  hud::Status s;
  s.hits = l.hits;
  for (const ClientModule* m : client_modules())  // rules with a player of their own
    if (m->status != nullptr && m->status(l, t, s)) {
      s.hits = l.hits;
      return s;
    }
  s.t = t;
  const PlayerState p = player_state(l);
  s.health = static_cast<int>(std::ceil(p.health));
  s.dead = p.dead;
  s.armour = static_cast<int>(field_named(l, 1, "armorvalue"));
  const int items = bits(field_named(l, 1, "items"));
  s.armour_class = (items & kArmour3) != 0   ? hud::ArmourClass::heavy
                   : (items & kArmour2) != 0 ? hud::ArmourClass::medium
                   : (items & kArmour1) != 0 ? hud::ArmourClass::light
                                             : hud::ArmourClass::none;
  s.ammo = {static_cast<int>(field_named(l, 1, "ammo_shells")),
            static_cast<int>(field_named(l, 1, "ammo_nails")),
            static_cast<int>(field_named(l, 1, "ammo_rockets")),
            static_cast<int>(field_named(l, 1, "ammo_cells"))};
  s.owned = 0;
  for (int k = 0; k < hud::kGuns; k++)
    if ((items & kWeaponBits[k]) != 0) s.owned = static_cast<uint8_t>(s.owned | (1u << k));
  const int held = bits(field_named(l, 1, "weapon"));
  s.weapon = hud::Weapon::melee;
  if (held != kBlade)
    for (int k = 0; k < hud::kGuns; k++)
      if (held == kWeaponBits[k]) s.weapon = static_cast<hud::Weapon>(k + 1);
  s.power_s[static_cast<size_t>(hud::Power::shield)] =
      power_left(l, items, item_bit(l, "IT_INVULNERABILITY", kShield), "invincible_finished");
  s.power_s[static_cast<size_t>(hud::Power::damage)] =
      power_left(l, items, item_bit(l, "IT_QUAD", kDamage), "super_damage_finished");
  s.power_s[static_cast<size_t>(hud::Power::cloak)] =
      power_left(l, items, item_bit(l, "IT_INVISIBILITY", kCloak), "invisible_finished");
  const int suit = item_bit(l, "IT_SUIT", kSuit);  // our own rules name its end without the "rad"
  s.power_s[static_cast<size_t>(hud::Power::suit)] = std::max(
      power_left(l, items, suit, "radsuit_finished"), power_left(l, items, suit, "suit_finished"));
  s.key_silver = (items & item_bit(l, "IT_KEY1", kKeySilver)) != 0;
  s.key_gold = (items & item_bit(l, "IT_KEY2", kKeyGold)) != 0;
  // The runes: the first four bits of the program's `serverflags`, carried from map to map.
  s.runes = static_cast<uint8_t>(bits(l.server->world.serverflags) & 15);
  s.frags = static_cast<int>(field_named(l, 1, "frags"));
  // The items word as a client is sent it: `items2` from bit 23 up when the program has one (a
  // mission pack's status bar reads its own weapons and items there), else the runes from 28.
  const bool items2 = l.progs != nullptr && ge::quakec::find_field(*l.progs, "items2") != nullptr;
  const auto word = [](float f) { return static_cast<uint32_t>(static_cast<int32_t>(f)); };
  s.items = word(field_named(l, 1, "items")) |
            (items2 ? word(field_named(l, 1, "items2")) << 23 : uint32_t{s.runes} << 28);
  s.in_hand = word(field_named(l, 1, "weapon"));
  s.current_ammo = static_cast<int>(field_named(l, 1, "currentammo"));
  s.speed = std::sqrt(p.velocity.x * p.velocity.x + p.velocity.y * p.velocity.y);
  s.in_air = !p.on_ground && !p.dead;
  s.water_level = static_cast<int>(field_named(l, 1, "waterlevel"));
  const int contents = static_cast<int>(field_named(l, 1, "watertype"));
  s.liquid = s.water_level == 0                        ? 0
             : contents == ge::shooter::kContentsLava  ? 3
             : contents == ge::shooter::kContentsSlime ? 2
             : contents == ge::shooter::kContentsWater ? 1
                                                       : 0;
  return s;
}

ge::camera::Subject subject_of(const Listen& l, ge::camera::FirstPersonRow& row) {
  const PlayerState p = player_state(l);
  ge::camera::Subject s;
  // The feet: the player's box reaches `kPlayerMins.z` under his origin.
  sh::Vec3f feet = p.origin;
  feet.z += ge::shooter::kPlayerMins.z;
  s.pos = engine_point(feet);
  const ge::camera::Vec3 v = engine_point(p.velocity);
  s.vel = v;
  s.grounded = p.on_ground;
  s.look_yaw = engine_heading(l.view.y + l.jump_aid.shown);  // the easy jump's swing as shown
  s.look_pitch = engine_pitch(l.view.x);
  s.heading = s.look_yaw;
  // The eye over the feet: the mod's view offset, 16 units under the origin dead (lying down). A
  // single-player program sets the dead eye itself (lowered on the floor, raised for a head).
  const bool own_eye = p.rules_view || l.campaign_host != nullptr;
  const double over = p.dead && !own_eye ? kDeadEyeUnits : static_cast<double>(p.view_ofs.z);
  row.eye_stand_m = row.eye_crouch_m = (over - ge::shooter::kPlayerMins.z) * ge::bsp::kUnitM;
  return s;
}

}  // namespace shooters_edge::client
