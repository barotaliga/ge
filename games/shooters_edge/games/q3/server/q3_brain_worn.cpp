// Quake III Arena's own bot brain with another game's weapons in the slots (the server's `sv_wear`,
// classic remix's `cr_items`). The bot folder knows only its own weapons: their shots, their
// weights and the brain's rows. A worn slot keeps its name (so the inventory reads as before), but
// what it fires replaces the folder's shot as a map starts, and it is weighed and fought with as
// the folder weapon it fights most like: the one whose shot is nearest (hits at once or flies, has
// a blast, scatters pellets, is lobbed, cuts up close; then hit, speed and blast's size), its
// weights read with that weapon's inventory slots showing the worn slot's. Another game's body
// (`sv_physics`, `cr_physics`) runs at its own speed: the library's top speeds, by which it judges
// a jump's run-up and foresees its moves, follow it. Its ground, air and water numbers are not
// handed over: the library foresees by the arena's own rule of them, and Quake's numbers under that
// rule played worse.
//
// ge:summary Quake III Arena's bot brain with worn weapons: their shots, and the weapon each
// ge:summary fights like for its weights and traits
// ge:keywords q3 bot-brain sv-wear cr-bots worn-arms fights-like weapon-weights lent-weights
// ge:keywords worn-shot remix-weapons sv-physics cr-physics worn-physics
// ge:skill bots shooter
// ge:test tests/shooters_edge_q3_brain_test.cpp
#include <array>
#include <span>
#include <vector>

#include "shooters_edge/games/q3/defs/q3_move.hpp"
#include "shooters_edge/games/q3/server/q3_aas_move.hpp"
#include "shooters_edge/games/q3/server/q3_bot_move.hpp"
#include "shooters_edge/games/q3/server/q3_brain_mind.hpp"
#include "shooters_edge/games/q3/server/q3_game.hpp"
#include "shooters_edge/games/q3/server/q3_worn_arms.hpp"

namespace shooters_edge::server {

namespace {

// A shot of another kind is this far before any number counts: whether it flies or hits at once
// and whether it scatters weigh most, then a fall and a blast.
constexpr float kWayApart = 20, kKindApart = 10;

// How far apart two sizes above 0 are: 0 when equal, 1 when one is twice the other.
float apart(float a, float b) {
  if (a <= 0 || b <= 0) return 0;
  return (a > b ? a / b : b / a) - 1;
}

Q3ShotLook look_of(const Q3BotWeapon& w, const Q3BrainArm* row) {
  return {.speed = w.speed,
          .radius = (w.fired.damage_kind & kQ3BotSplashes) != 0 ? w.fired.radius : 0,
          .damage = w.fired.damage * (w.shots > 0 ? w.shots : 1),
          .scatters = w.shots > 1,
          .lobbed = row != nullptr && row->lobbed,
          .close = row != nullptr && row->close};
}

Q3ShotLook look_of(const Q3WornShot& s) {
  return {.speed = s.speed,
          .radius = s.radius,
          .damage = s.damage,
          .scatters = s.pellets > 1,
          .lobbed = s.falls,
          .close = s.melee};
}

int32_t hit_of(const Q3BotWeapon& w) { return w.fired.damage * (w.shots > 0 ? w.shots : 1); }

const Q3BrainArm* row_named(const Q3Brains& br, const std::string& weapon) {
  for (const Q3BrainArm& row : br.arms.arms)
    if (row.weapon == weapon) return &row;
  return nullptr;
}

}  // namespace

int32_t q3_brain_fights_like(const Q3ShotLook& shot, std::span<const Q3ShotLook> folder) {
  int32_t best = -1;
  float best_apart = 0;
  for (size_t n = 0; n < folder.size(); ++n) {
    const Q3ShotLook& f = folder[n];
    if (f.damage <= 0 || f.close != shot.close) continue;  // only a cut is fought like a cut
    float d = 0;
    if ((f.speed > 0) != (shot.speed > 0)) d += kWayApart;
    if (f.scatters != shot.scatters) d += kWayApart;
    if ((f.radius > 0) != (shot.radius > 0)) d += kKindApart;
    if (f.lobbed != shot.lobbed) d += kKindApart;
    d += apart(static_cast<float>(f.damage), static_cast<float>(shot.damage));
    if (f.speed > 0 && shot.speed > 0) d += apart(f.speed, shot.speed);
    if (f.radius > 0 && shot.radius > 0) d += apart(f.radius, shot.radius);
    if (best < 0 || d < best_apart) {
      best = static_cast<int32_t>(n);
      best_apart = d;
    }
  }
  return best;
}

void q3_brain_know_arms(Q3Brains& br) {
  const std::vector<Q3BotWeapon>& own = br.folder_weapons.weapons;
  const std::vector<Q3BotWeapon>& now = br.lib.weapons.weapons;
  br.known.assign(now.size(), Q3ArmKnown{});
  std::vector<Q3ShotLook> folder(own.size());
  for (size_t n = 0; n < own.size(); ++n)
    if (own[n].valid) folder[n] = look_of(own[n], row_named(br, own[n].name));
  for (size_t n = 0; n < now.size(); ++n) {
    const Q3BotWeapon& w = now[n];
    if (!w.valid) continue;
    Q3ArmKnown& k = br.known[n];
    k.like = static_cast<int32_t>(n);
    const profiles::WeaponRow* worn =
        br.worn != nullptr && n < static_cast<size_t>(gc::kQ3WeaponCount) ? br.worn->arm[n]
                                                                          : nullptr;
    if (worn != nullptr) {
      const int32_t like =
          q3_brain_fights_like(look_of(q3_worn_shot(*worn, br.worn->by_row)), folder);
      if (like >= 0) k.like = like;
    }
    const Q3BrainArm* own_row = row_named(br, w.name);
    if (own_row != nullptr) {
      k.held_slot = q3_brain_item_slot(br, own_row->held);
      k.ammo_slot = own_row->ammo.empty() ? -1 : q3_brain_item_slot(br, own_row->ammo);
    }
    k.row = row_named(br, own[static_cast<size_t>(k.like)].name);
  }
}

void q3_brain_wear(Q3Brains& br) {
  const Q3Wear* wear = br.game->set.wear;
  if (wear == br.worn) return;
  br.worn = wear;
  br.lib.weapons = br.folder_weapons;
  if (wear != nullptr)
    for (Q3BotWeapon& w : br.lib.weapons.weapons) {
      if (!w.valid || w.number <= 0 || w.number >= gc::kQ3WeaponCount) continue;
      const profiles::WeaponRow* row = wear->arm[w.number];
      if (row == nullptr) continue;
      const Q3WornShot shot = q3_worn_shot(*row, wear->by_row);
      w.speed = shot.speed;
      w.shots = shot.pellets;
      w.fired.damage = shot.damage / shot.pellets;
      w.fired.radius = shot.radius;
      w.fired.fuse = shot.fuse;
      w.fired.gravity = shot.falls ? 1.0f : 0.0f;
      w.fired.damage_kind = shot.radius > 0 ? (w.fired.damage_kind | kQ3BotSplashes)
                                            : (w.fired.damage_kind & ~kQ3BotSplashes);
    }
  q3_brain_know_arms(br);
}

void q3_brain_wear_physics(Q3Brains& br) {
  if (!br.lib.lib) return;
  Q3AasPhysics p = ge::gen3::aas_physics_from(br.lib.settings);
  const Q3Settings& set = br.game->set;
  if (set.worn_speed > 0) {  // another game's speed
    const float faster = set.worn_speed / static_cast<float>(gc::kQ3DefaultSpeed);
    p.max_walk *= faster;
    p.max_crouch *= faster;
    p.max_swim *= faster * set.feel.swim_scale / gc::kQ3SwimScale;
  }
  br.lib.lib->physics = p;
}

int32_t q3_brain_best_weapon(const Q3Brains& br, const Q3Mind& m) {
  const Q3BotWeaponState& ws = m.weapons;
  if (!ws.weights) return 0;
  const std::vector<Q3BotWeapon>& list = br.lib.weapons.weapons;
  std::vector<int32_t> lent;
  int32_t best = 0;
  float best_weight = 0;
  for (size_t n = 0; n < list.size() && n < ws.weight_of.size() && n < br.known.size(); ++n) {
    if (!list[n].valid) continue;
    const Q3ArmKnown& k = br.known[n];
    const auto like = static_cast<size_t>(k.like < 0 ? static_cast<int32_t>(n) : k.like);
    if (like >= ws.weight_of.size() || ws.weight_of[like] < 0) continue;
    std::span<const int32_t> inventory = m.inventory;
    if (like != n) {  // the weapon it fights like, its slots reading this one's
      lent = m.inventory;
      const Q3ArmKnown& l = br.known[like];
      const auto held = [&m](int32_t slot) {
        return slot >= 0 && slot < static_cast<int32_t>(m.inventory.size())
                   ? m.inventory[static_cast<size_t>(slot)]
                   : 0;
      };
      const int32_t own_held = held(k.held_slot), own_ammo = held(k.ammo_slot);
      if (l.held_slot >= 0 && l.held_slot < static_cast<int32_t>(lent.size()))
        lent[static_cast<size_t>(l.held_slot)] = own_held;
      if (l.ammo_slot >= 0 && l.ammo_slot < static_cast<int32_t>(lent.size()))
        lent[static_cast<size_t>(l.ammo_slot)] = own_ammo;
      inventory = lent;
    }
    const float w = ge::gen3::bot_weight(*ws.weights, ws.weight_of[like], inventory);
    // Two weapons fought alike weigh the same: the one that hits harder is taken.
    const bool harder =
        w == best_weight && w > 0 && hit_of(list[n]) > hit_of(list[static_cast<size_t>(best)]);
    if (w > best_weight || harder) {
      best_weight = w;
      best = static_cast<int32_t>(n);
    }
  }
  return best;
}

}  // namespace shooters_edge::server
