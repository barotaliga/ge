// Copyright (C) 1997-2001 Id Software, Inc. (GPL-2.0-or-later): the view's tints in lava, slime and
// water and at a pickup. Changed for gameengine2: kept as data in this engine's own tables; every
// routine is ours.
//
// Quake II's screen tint (q2_blend.hpp states the rules).
//
// ge:summary Quake II's screen tint, worked out a frame at a time for each player
// ge:keywords q2 blend screen-tint damage-flash pickup-flash
// ge:skill shooter
// ge:test tests/shooters_edge_q2_fight_test.cpp
#include "shooters_edge/games/q2/server/q2_blend.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "bsp/trace.hpp"
#include "shooters_edge/games/q2/server/q2_map.hpp"
#include "shooters_edge/games/q2/server/q2_powers.hpp"
#include "shooters_edge/games/q2/server/q2_server.hpp"

namespace shooters_edge::server {

namespace {

// The frames of 0.1 s a power has left (0 when it is not held).
int64_t frames_left(double until, double now) {
  return until > now ? static_cast<int64_t>(std::floor((until - now) * 10 + 0.5)) : 0;
}

// A colour over the whole view, built up a layer at a time: each layer covers what is under it by
// its own strength.
struct Wash {
  float rgba[4] = {0, 0, 0, 0};
  void lay(const float* rgb, float strength) {
    if (strength <= 0) return;
    const float now = rgba[3] + (1 - rgba[3]) * strength;
    const float keep = rgba[3] / now;
    for (int k = 0; k < 3; k++) rgba[k] = rgba[k] * keep + rgb[k] * (1 - keep);
    rgba[3] = now;
  }
};

// What the eye is in, and the colour it gives the view: the first row that holds.
struct Medium {
  int32_t contents;
  float tint[4];
};
constexpr int32_t kSolid = 1, kLava = 8, kSlime = 16, kWater = 32;
constexpr Medium kMedia[] = {
    {kSolid | kLava, {1, 0.3f, 0, 0.6f}},
    {kSlime, {0, 0.1f, 0.05f, 0.6f}},
    {kWater, {0.5f, 0.3f, 0.2f, 0.4f}},
};
constexpr float kPickupTint[] = {0.85f, 0.7f, 0.3f};

// This frame's blows made the flash: stronger by their count, coloured by what took them (blood,
// armour, power armour); then they are cleared.
void flash_of_blows(Q2Player& p) {
  int& blood = p.blow_parts[0];
  int& armour = p.blow_parts[1];
  int& power = p.blow_parts[2];
  if (const int real = blood + armour + power; real > 0) {
    const float more = float(std::max(real, 10)) * 0.01f;
    p.damage_alpha = std::clamp(std::max(p.damage_alpha, 0.0f) + more, 0.2f, 0.6f);
    const float share[] = {float(blood) / float(real), float(armour) / float(real),
                           float(power) / float(real)};
    p.damage_rgb[0] = share[0] + share[1];
    p.damage_rgb[1] = share[1] + share[2];
    p.damage_rgb[2] = share[1];
  }
  blood = armour = power = 0;
}

// Something taken since the last frame starts the pickup flash.
void flash_of_pickups(Q2Player& p) {
  if (p.taken.size() < p.taken_seen) p.taken_seen = 0;  // a new life's list
  if (p.taken.size() > p.taken_seen) p.bonus_alpha = 0.25f;
  p.taken_seen = p.taken.size();
}

}  // namespace

void blend_frame(Q2Server& s, int slot) {
  Q2Player& p = s.players[slot];
  Wash whole, apart;  // `apart` is the same without the damage flash
  const auto both = [&](const float* rgb, float strength) {
    whole.lay(rgb, strength);
    apart.lay(rgb, strength);
  };
  sh::Vec3f eye = p.seen.offset;
  eye.x += float(p.move.origin[0]) * 0.125f;
  eye.y += float(p.move.origin[1]) * 0.125f;
  eye.z += float(p.move.origin[2]) * 0.125f;
  const int32_t around = map_contents(s, eye);  // a mover's water too
  for (const Medium& medium : kMedia)
    if ((around & medium.contents) != 0) {
      both(medium.tint, medium.tint[3]);
      break;
    }
  // One power, the first held, blinking in its last 3 s.
  if (const SqPower* power = sq_first_power(p, s.level_time)) {
    const int64_t left = frames_left(p.*power->until, s.level_time);
    if (left > 30 || (left & 4) != 0) both(power->tint, power->tint[3]);
  }
  flash_of_blows(p);
  flash_of_pickups(p);
  whole.lay(p.damage_rgb, p.damage_alpha);
  std::copy_n(p.damage_rgb, 3, p.damage_blend);
  p.damage_blend[3] = std::max(p.damage_alpha, 0.0f);
  both(kPickupTint, p.bonus_alpha);
  p.damage_alpha = std::max(0.0f, p.damage_alpha - 0.06f);
  p.bonus_alpha = std::max(0.0f, p.bonus_alpha - 0.1f);
  std::copy_n(whole.rgba, 4, p.blend);
  std::copy_n(apart.rgba, 4, p.blend_apart);
}

}  // namespace shooters_edge::server
