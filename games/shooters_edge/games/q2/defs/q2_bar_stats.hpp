// QUAKE II'S STATUS BAR IN NUMBERS: the one place a player becomes the stats its bar's program
// reads. Quake II's own rules fill a `Q2BarSight` from their player (games/q2/server/q2_bar.cpp),
// and so does whatever shows the bar over another game's rules (games/q2/client/q2_worn_bar.cpp):
// each hands in what it knows and the picture numbers of its own list, and the bar's behaviour
// (what hides at nothing, how long a pickup and a blow stay, how seconds round, power armour taking
// turns with the armour worn) is written once, here.
//
// ge:summary Quake II's bar stats from what a player holds, the same for its rules and a remix's
// ge:keywords q2 status-bar stats q2_bar_stats q2-bar-sight pickup flash seconds worn-bar one-path
// ge:skill ui classic
// ge:test tests/shooters_edge_remix_worn_test.cpp
#pragma once

#include <algorithm>
#include <array>
#include <cstdint>

namespace ge::classic {

inline constexpr int kQ2BarStats = 32;
inline constexpr double kQ2PickupS = 3.0;  // how long a pickup's name and picture stay, s
inline constexpr int kQ2BlowHealth = 1, kQ2BlowArmour = 2;  // a blow's bits

// What the bar shows of a player. A picture is a number in the filler's own list, 0 none.
struct Q2BarSight {
  int health_pic = 0;
  double health = 0;
  int ammo_pic = 0, ammo = 0;  // no picture: the weapon in hand uses none
  int armour_pic = 0, armour = 0;
  int power_pic = 0, cells = 0;  // power armour switched on, and what drives it
  int picked_pic = 0, picked_name = 0;
  double picked_ago = 1e9;  // s
  int timer_pic = 0;        // the first power-up running
  double timer_left = 0;    // s
  int frags = 0;
  int blow = 0;       // the blows of this moment, by bits
  int64_t frame = 0;  // the bar's tenths of a second
};

constexpr int16_t q2_stat(double v) {
  return static_cast<int16_t>(std::clamp(v, -32768.0, 32767.0));
}

// The stats the program reads for `p`; the selected item, the help slot and the screens (6, 11,
// 12, 13) are left 0 for rules that have them.
constexpr std::array<int16_t, kQ2BarStats> q2_bar_stats(const Q2BarSight& p) {
  std::array<int16_t, kQ2BarStats> s{};
  s[0] = q2_stat(p.health_pic);
  s[1] = q2_stat(std::max(p.health, -99.0));
  if (p.ammo_pic > 0) {
    s[2] = q2_stat(p.ammo_pic);
    s[3] = q2_stat(p.ammo);
  }
  const bool worn = p.armour_pic > 0 && p.armour > 0;
  const bool powered = p.power_pic > 0 && p.cells > 0;
  if (powered && (!worn || (p.frame & 8) != 0)) {
    s[4] = q2_stat(p.power_pic);
    s[5] = q2_stat(p.cells);
  } else if (worn) {
    s[4] = q2_stat(p.armour_pic);
    s[5] = q2_stat(p.armour);
  }
  if (p.picked_name > 0 && p.picked_ago <= kQ2PickupS) {
    s[7] = q2_stat(p.picked_pic);
    s[8] = q2_stat(p.picked_name);
  }
  if (p.timer_pic > 0 && p.timer_left > 0) {
    s[9] = q2_stat(p.timer_pic);
    // Whole seconds, rounded down from the tenths left.
    s[10] = static_cast<int16_t>(static_cast<int64_t>(p.timer_left * 10.0 + 1e-6) / 10);
  }
  s[14] = q2_stat(p.frags);
  s[15] = static_cast<int16_t>(p.blow);
  return s;
}

}  // namespace ge::classic
