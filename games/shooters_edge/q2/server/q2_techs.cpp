// What each tech does and where it lies: q2_techs.hpp says how the set works.
//
// ge:summary Quake II's four techs on our server: placing, taking, throwing, and their effects
// ge:keywords q2-techs techs_frame tech_touch tech_drop autodoc time-accel ctf-tech1-wav
// ge:skill shooter
// ge:test tests/shooters_edge_q2_techs_test.cpp
#include "shooters_edge/q2/server/q2_techs.hpp"

#include <algorithm>
#include <vector>

#include "core/prng.hpp"
#include "shooters_edge/q2/server/q2_ctf.hpp"
#include "shooters_edge/q2/server/q2_fight.hpp"
#include "shooters_edge/q2/server/q2_fight_kit.hpp"
#include "shooters_edge/q2/server/q2_server.hpp"
#include "shooters_edge/q2/server/q2_server_internal.hpp"

namespace shooters_edge::server {

namespace rules = detail::q2_server;

namespace {

constexpr int kNoTechs = 524288;  // dmflags
constexpr double kFirst_s = 2;    // into the level they come
constexpr double kLies_s = 60;    // on the floor before it tries another place
constexpr double kTellEvery_s = 2;
constexpr double kHeardEvery_s = 1;
constexpr double kDoseEvery_s = 0.5;  // a dose of health, and one of armour, each takes this long
constexpr int kDose = 5, kHealsTo = 150;
constexpr float kHop = 300;  // units a second up, as it is thrown
constexpr float kDrift = 100;
constexpr float kAbove = 16;  // units over the start it is thrown from

constexpr const char* kSounds[] = {"ctf/tech1.wav", "ctf/tech2.wav", "ctf/tech3.wav",
                                   "ctf/tech4.wav", "ctf/tech2x.wav"};
constexpr const char* kAmplifiedQuad = kSounds[kQ2Techs];
constexpr const char* sound_of(Q2Tech tech) { return kSounds[int(tech) - 1]; }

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
  Q2Drop* d = fight_drop_at(s, from.origin + sh::Vec3f{0, 0, kAbove}, kSqItems[item].classname);
  if (d == nullptr) return;  // every row for things thrown is in use: the next frame's
  d->velocity = sh::angle_vectors({0, yaw, 0}).forward * kDrift;
  d->velocity.z = kHop;
  d->dies_at = s.level_time + kLies_s;
}

void hear(Q2Server& s, int slot, const char* sample) {
  Q2TechSeat& seat = s.players[slot].tech;
  if (s.level_time < seat.heard_at + kHeardEvery_s) return;
  seat.heard_at = s.level_time;
  fight_item_sound(s, slot, sample);
}

void dose(Q2Server& s, int slot) {
  Q2Player& p = s.players[slot];
  if (s.level_time + 0.001 < p.tech.heals_at) return;
  double busy = 0;
  if (p.health < float(kHealsTo)) {
    p.health = std::min(p.health + float(kDose), float(kHealsTo));
    busy += kDoseEvery_s;
  }
  int& armour = p.body.armour_count;
  if (p.body.armour != SqArmour::none && armour > 0 && armour < kHealsTo) {
    armour = std::min(armour + kDose, kHealsTo);
    busy += kDoseEvery_s;
  }
  if (busy <= 0) return;
  p.tech.heals_at = s.level_time + busy;
  hear(s, slot, sound_of(Q2Tech::autodoc));
}

}  // namespace

std::span<const char* const> tech_sounds() { return kSounds; }

bool techs_on(const Q2Server& s) { return ctf_on(s) && !fight_anyflag(s, kNoTechs); }

bool tech_item(int item) {
  return item >= 0 && item < kSqItemCount && kSqItems[item].kind == SqKind::tech;
}

int tech_item_of(const Q2Server& s, int slot) {
  if (slot < 0 || slot >= sh::kMaxClients || !ctf_on(s)) return -1;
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
  if (!ctf_on(s)) return;
  for (int t = 1; t <= kQ2Techs && techs_on(s) && s.level_time >= kFirst_s; t++) {
    const int item = item_of(static_cast<Q2Tech>(t));
    if (!held_by_anyone(s, item) && !lies_somewhere(s, item)) place(s, item);
  }
  for (int i = 0; i < sh::kMaxClients; i++)
    if (s.clients[i].active && s.players[i].alive && tech_of(s, i) == Q2Tech::autodoc) dose(s, i);
}

bool tech_touch(Q2Server& s, int slot, const Q2Drop& drop, bool& taken) {
  taken = false;
  if (!tech_item(drop.item)) return false;
  Q2Player& p = s.players[slot];
  if (tech_of(s, slot) != Q2Tech::none) {
    if (s.level_time >= p.tech.told_at + kTellEvery_s) {
      p.tech.told_at = s.level_time;
      fight_print(s, slot, "One tech at a time. Drop yours to take this one.\n", 2);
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
  d->dies_at = s.level_time + kLies_s;
  s.players[slot].body.counts[item] = 0;
}

void tech_lost(Q2Server& s, int slot) {
  const int item = tech_item_of(s, slot);
  if (item < 0) return;
  s.players[slot].body.counts[item] = 0;
  Q2Drop* d = fight_toss(s, slot, item);
  if (d == nullptr) return;  // placed anew by the next frame
  constexpr int kFling = 300;
  d->owner = -1;
  d->takeable_at = 0;
  d->velocity.x = static_cast<float>(ge::core::int_in(s.rng, -kFling, kFling));
  d->velocity.y = static_cast<float>(ge::core::int_in(s.rng, -kFling, kFling));
  d->dies_at = s.level_time + kLies_s;
}

int tech_harm_done(const Q2Server& s, int attacker, int damage) {
  return tech_of(s, attacker) == Q2Tech::amplifier ? damage * 2 : damage;
}

int tech_harm_felt(Q2Server& s, int target, int damage) {
  if (damage <= 0 || tech_of(s, target) != Q2Tech::shield) return damage;
  hear(s, target, sound_of(Q2Tech::shield));
  return damage / 2;
}

void tech_fired(Q2Server& s, int slot) {
  const Q2Tech tech = tech_of(s, slot);
  if (tech == Q2Tech::amplifier)
    hear(s, slot, s.players[slot].quad_until > s.level_time ? kAmplifiedQuad : sound_of(tech));
  else if (tech == Q2Tech::accel)
    hear(s, slot, sound_of(tech));
}

}  // namespace shooters_edge::server
