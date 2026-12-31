// What each tech does and where it lies: q2_techs.hpp says how the set works.
//
// ge:summary Quake II's four techs on our server: placing, taking, throwing, and their effects
// ge:keywords q2-techs techs_frame tech_touch tech_drop autodoc time-accel ctf-tech1-wav
// ge:skill shooter
// ge:test tests/shooters_edge_q2_techs_test.cpp
#include "shooters_edge/games/q2/server/q2_techs.hpp"

#include <algorithm>
#include <vector>

#include "core/prng.hpp"
#include "shooters_edge/games/q2/server/q2_ctf.hpp"
#include "shooters_edge/games/q2/server/q2_fight.hpp"
#include "shooters_edge/games/q2/server/q2_fight_kit.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"
#include "shooters_edge/games/q2/server/q2_server_internal.hpp"

namespace shooters_edge::server {

namespace rules = detail::q2_server;

namespace {

constexpr int kNoTechs = 524288;  // dmflags

constexpr const char* kSounds[] = {gc::kQ2TechRows[0].sound, gc::kQ2TechRows[1].sound,
                                   gc::kQ2TechRows[2].sound, gc::kQ2TechRows[3].sound,
                                   gc::kQ2TechAmplifiedQuad};
constexpr const char* sound_of(Q2Tech tech) { return gc::q2_tech_row(tech).sound; }

int item_of(Q2Tech tech) {
  for (int i = 0; i < kSqItemCount; i++)
    if (tech_item(i) && kSqItems[i].amount == int(tech)) return i;
  return -1;
}

bool held_by_anyone(const Q2Server& s, int item) {
  for (int i = 0; i < sh::kMaxClients; i++)
    if (s.clients[i].active && s.players[i].body.counts[item] > 0) return true;
  return false;
}

bool lies_somewhere(const Q2Server& s, int item) {
  return std::any_of(std::begin(s.drops), std::end(s.drops),
                     [&](const Q2Drop& d) { return d.live && d.item == item; });
}

// Thrown up from a start picked at random, a random way along the floor.
void place(Q2Server& s, int item) {
  std::vector<const Q2Entity*> starts;
  for (const Q2Entity& e : s.entities)
    if (e.classname == "info_player_deathmatch") starts.push_back(&e);
  if (starts.empty()) return;
  const Q2Entity& from = *starts[ge::core::pick_index(s.rng, starts.size())];
  const float yaw = static_cast<float>(ge::core::int_in(s.rng, 0, 359));
  Q2Drop* d =
      fight_drop_at(s, from.origin + sh::Vec3f{0, 0, gc::kQ2TechAbove}, kSqItems[item].classname);
  if (d == nullptr) return;  // every row for things thrown is in use: the next frame's
  d->velocity = sh::angle_vectors({0, yaw, 0}).forward * gc::kQ2TechDrift;
  d->velocity.z = gc::kQ2TechHop;
  d->dies_at = s.level_time + gc::kQ2TechLies_s;
}

void hear(Q2Server& s, int slot, const char* sample) {
  Q2TechSeat& seat = s.players[slot].tech;
  if (s.level_time < seat.heard_at + gc::kQ2TechHeardEvery_s) return;
  seat.heard_at = s.level_time;
  fight_item_sound(s, slot, sample);
}

void dose(Q2Server& s, int slot) {
  Q2Player& p = s.players[slot];
  int none = 0;
  int& armour = p.body.armour != SqArmour::none ? p.body.armour_count : none;
  if (gc::q2_tech_dose(p.health, armour, p.tech.heals_at, s.level_time))
    hear(s, slot, sound_of(Q2Tech::autodoc));
}

// The server as the set's keeper (q2_techs_whole).
struct Keeper {
  Q2Server& s;
  bool tech_about(Q2Tech t) const {
    const int item = item_of(t);
    return held_by_anyone(s, item) || lies_somewhere(s, item);
  }
  void tech_place(Q2Tech t) { place(s, item_of(t)); }
};

}  // namespace

std::span<const char* const> tech_sounds() { return kSounds; }

bool techs_on(const Q2Server& s) { return s.techs && !fight_anyflag(s, kNoTechs); }

bool tech_item(int item) {
  return item >= 0 && item < kSqItemCount && kSqItems[item].kind == SqKind::tech;
}

int tech_item_of(const Q2Server& s, int slot) {
  if (slot < 0 || slot >= sh::kMaxClients || !s.techs) return -1;
  const SqBody& b = s.players[slot].body;
  for (int i = 0; i < kSqItemCount; i++)
    if (b.counts[i] > 0 && tech_item(i)) return i;
  return -1;
}

Q2Tech tech_of(const Q2Server& s, int slot) {
  const int item = tech_item_of(s, slot);
  return item < 0 ? Q2Tech::none : static_cast<Q2Tech>(kSqItems[item].amount);
}

void techs_frame(Q2Server& s) {
  if (!s.techs) return;
  if (Keeper k{s}; techs_on(s)) gc::q2_techs_whole(k, s.level_time);
  for (int i = 0; i < sh::kMaxClients; i++)
    if (s.clients[i].active && s.players[i].alive && tech_of(s, i) == Q2Tech::autodoc) dose(s, i);
}

bool tech_touch(Q2Server& s, int slot, const Q2Drop& drop, bool& taken) {
  taken = false;
  if (!tech_item(drop.item)) return false;
  Q2Player& p = s.players[slot];
  if (tech_of(s, slot) != Q2Tech::none) {
    if (s.level_time >= p.tech.told_at + gc::kQ2TechToldEvery_s) {
      p.tech.told_at = s.level_time;
      fight_print(s, slot, gc::kQ2TechOneEach, 2);
    }
    return true;
  }
  taken = true;
  p.body.counts[drop.item] = 1;
  p.tech.heals_at = 0;
  p.taken.push_back(drop.item);
  fight_taken_sound(s, slot, drop.item);
  fight_took(s, slot, drop.item);
  return true;
}

void tech_drop(Q2Server& s, int slot) {
  const int item = tech_item_of(s, slot);
  if (item < 0 || !s.players[slot].alive) {
    fight_print(s, slot, "You have no tech to drop.\n", 2);
    return;
  }
  Q2Drop* d = fight_toss(s, slot, item);
  if (d == nullptr) return;
  d->dies_at = s.level_time + gc::kQ2TechLies_s;
  s.players[slot].body.counts[item] = 0;
}

void tech_lost(Q2Server& s, int slot) {
  const int item = tech_item_of(s, slot);
  if (item < 0) return;
  s.players[slot].body.counts[item] = 0;
  Q2Drop* d = fight_toss(s, slot, item);
  if (d == nullptr) return;  // placed anew by the next frame
  d->owner = -1;
  d->takeable_at = 0;
  d->velocity.x = static_cast<float>(ge::core::int_in(s.rng, -gc::kQ2TechFling, gc::kQ2TechFling));
  d->velocity.y = static_cast<float>(ge::core::int_in(s.rng, -gc::kQ2TechFling, gc::kQ2TechFling));
  d->dies_at = s.level_time + gc::kQ2TechLies_s;
}

int tech_harm_done(const Q2Server& s, int attacker, int damage) {
  return static_cast<int>(gc::q2_tech_does(tech_of(s, attacker), static_cast<float>(damage)));
}

int tech_harm_felt(Q2Server& s, int target, int damage) {
  if (!gc::q2_tech_shields(tech_of(s, target), float(damage))) return damage;
  hear(s, target, sound_of(Q2Tech::shield));
  return damage / 2;
}

void tech_fired(Q2Server& s, int slot) {
  const Q2Tech tech = tech_of(s, slot);
  if (tech == Q2Tech::amplifier)
    hear(s, slot,
         s.players[slot].quad_until > s.level_time ? gc::kQ2TechAmplifiedQuad : sound_of(tech));
  else if (tech == Q2Tech::accel)
    hear(s, slot, sound_of(tech));
}

}  // namespace shooters_edge::server
