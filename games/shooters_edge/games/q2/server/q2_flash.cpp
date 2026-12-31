// Quake II's muzzle flashes as data (q2_flash.hpp). The values and what each shows and plays:
// porting/shooters-edge/q2-flashes.md; where each gun is: defs/q2_muzzles.hpp, which the shots
// leave from too.
//
// ge:summary Quake II's muzzle flashes by value: the player's and the monsters' tables
// ge:keywords q2 muzzle-flash flash-table
// ge:skill shooter
// ge:test tests/shooters_edge_q2_flash_test.cpp
#include "shooters_edge/games/q2/server/q2_flash.hpp"

#include <array>

#include "shooters_edge/games/q2/defs/q2_muzzles.hpp"

namespace shooters_edge::server {

namespace {

using S = Q2FlashSound;

constexpr float kYellow[3] = {1, 1, 0}, kOrange[3] = {1, 0.5f, 0}, kRocket[3] = {1, 0.5f, 0.2f};
constexpr float kRail[3] = {0.5f, 0.5f, 1}, kGreen[3] = {0, 1, 0};

constexpr Q2Flash make(const float (&c)[3], const char* look, S a = {}, S b = {}, S d = {}) {
  Q2Flash f;
  for (int i = 0; i < 3; i++) f.rgb[i] = c[i];
  f.look = look;
  f.sounds[0] = a;
  f.sounds[1] = b;
  f.sounds[2] = d;
  return f;
}

constexpr S kMachineGun{"weapons/machgf%db.wav", 5};

std::array<Q2Flash, 40> player_table() {
  std::array<Q2Flash, 40> t{};
  t[0] = make(kYellow, "blaster", {"weapons/blastf1a.wav"});
  t[1] = make(kYellow, "gun", kMachineGun);
  t[2] = make(kYellow, "gun", {"weapons/shotgf1b.wav"}, {"weapons/shotgr1b.wav", 0, 0, 0.1f});
  const float cg1[3] = {1, 0.25f, 0}, cg2[3] = {1, 0.5f, 0};
  t[3] = make(cg1, "gun", kMachineGun);
  t[4] = make(cg2, "gun", kMachineGun, {"weapons/machgf%db.wav", 5, 1, 0.05f});
  t[4].radius = 225;
  t[5] = make(kYellow, "gun", kMachineGun, {"weapons/machgf%db.wav", 5, 1, 0.033f},
              {"weapons/machgf%db.wav", 5, 1, 0.066f});
  t[5].radius = 250;
  t[6] = make(kRail, "rail", {"weapons/railgf1a.wav"}, {"weapons/railgr1b.wav", 0, 0, 0.4f});
  t[7] = make(kRocket, "rocket", {"weapons/rocklf1a.wav"}, {"weapons/rocklr1b.wav", 0, 0, 0.1f});
  t[8] = make(kOrange, "rocket", {"weapons/grenlf1a.wav"}, {"weapons/grenlr1b.wav", 0, 0, 0.1f});
  t[12] = make(kGreen, "bfg", {"weapons/bfg__f1y.wav"});
  t[13] = make(kYellow, "gun", {"weapons/sshotf1b.wav"});
  t[14] = make(kYellow, "blaster", {"weapons/hyprbf1a.wav"});
  // The mission packs' guns (a mod's game library sends them).
  const float ripper[3] = {1, 0.5f, 0.5f}, blue[3] = {0, 0, 1}, etf[3] = {0.9f, 0.7f, 0};
  t[16] = make(ripper, "blaster", {"weapons/rippfire.wav"});
  t[17] = make(blue, "blaster");  // a light and the flash, silent: no pack sends it from a player
  t[18] = make(ripper, "rocket", {"weapons/plasshot.wav"});
  t[19] = make(kGreen, nullptr);
  t[20] = make(ripper, nullptr);
  t[30] = make(etf, "gun", {"weapons/nail1.wav"});
  t[31] = make(kOrange, "rocket", {"weapons/grenlf1a.wav"}, {"weapons/proxlr1a.wav", 0, 0, 0.1f});
  t[32] = make(kYellow, "gun", {"weapons/shotg2.wav"});
  t[33] = make(kYellow, nullptr);
  t[33].light_s = 0.1f;
  t[34] = make(kGreen, "blaster", {"weapons/blastf1a.wav"});
  const float dark[3] = {-1, -1, -1}, red[3] = {1, 0, 0}, cyan[3] = {0, 1, 1};
  t[35] = make(dark, nullptr, {"weapons/disint2.wav"});
  t[36] = make(red, nullptr);
  t[37] = make(kYellow, nullptr);
  t[38] = make(blue, nullptr);
  t[39] = make(cyan, nullptr);
  for (int v = 36; v <= 39; v++) t[size_t(v)].light_s = 0.1f;
  return t;
}

// A monster's gun: what it shows and plays.
Q2Flash gun(const float (&c)[3], const char* look, S sound, bool puff = false, bool smoke = false) {
  Q2Flash f = make(c, look, sound);
  f.puff = puff;
  f.smoke = smoke;
  return f;
}

const std::array<Q2Flash, 289>& monster_table() {
  static const std::array<Q2Flash, 289> table = [] {
    std::array<Q2Flash, 289> t{};
    const auto put = [&t](int first, int last, const Q2Flash& f) {
      for (int v = first; v <= last; v++) t[size_t(v)] = f;
    };
    const S infantry{"infantry/infatck1.wav"}, none{};
    const S soldier_mg{"soldier/solatck3.wav"}, soldier_bolt{"soldier/solatck2.wav"};
    const S soldier_sg{"soldier/solatck1.wav"};
    put(1, 3, gun(kYellow, "blaster", {"tank/tnkatck3.wav"}));
    put(4, 22, gun(kYellow, "gun", {"tank/tnkatk2%c.wav", 5}, true, true));
    put(23, 25, gun(kRocket, "rocket", {"tank/tnkatck1.wav"}));
    put(26, 38, gun(kYellow, "gun", infantry, true, true));
    // The soldier: blaster, shotgun, machine gun in each posture.
    for (const int v : {39, 40, 83, 86, 89, 92, 95, 98})
      put(v, v, gun(kYellow, "blaster", soldier_bolt));
    for (const int v : {41, 42, 84, 87, 90, 93, 96, 99})
      put(v, v, gun(kYellow, "gun", soldier_sg, false, true));
    for (const int v : {43, 44, 85, 88, 91, 94, 97, 100})
      put(v, v, gun(kYellow, "gun", soldier_mg, true, true));
    put(45, 52, gun(kYellow, "gun", {"gunner/gunatck2.wav"}, true, true));
    put(53, 56, gun(kOrange, "rocket", {"gunner/gunatck3.wav"}));
    put(57, 57, gun(kRocket, "rocket", {"chick/chkatck2.wav"}));
    put(58, 59, gun(kYellow, "blaster", {"flyer/flyatck3.wav"}));
    put(60, 60, gun(kYellow, "blaster", {"medic/medatck1.wav"}));
    put(61, 61, gun(kRail, "rail", none));
    put(62, 62, gun(kYellow, "blaster", {"hover/hovatck1.wav"}));
    put(63, 63, gun(kYellow, "gun", infantry, true, true));
    put(64, 69, gun(kYellow, "gun", infantry, true, true));
    put(70, 72, gun(kRocket, "rocket", {"tank/rocket.wav"}));
    put(73, 77, gun(kYellow, "gun", {"infantry/infatck1.wav", 0, 1, 0, 0}, true, true));
    put(78, 81, gun(kRocket, "rocket", {"tank/rocket.wav"}));
    put(82, 82, gun(kYellow, "blaster", {"floater/fltatck1.wav"}));
    put(101, 101, gun({0.5f, 1, 0.5f}, "bfg", none));
    put(102, 118, gun(kYellow, "blaster", {"makron/blaster.wav"}));
    put(119, 119, gun(kRail, "rail", none));
    put(120, 125, gun(kYellow, "gun", {"boss3/xfire.wav"}, true, true));
    put(126, 131, gun(kYellow, "gun", none, true, true));
    put(132, 132, gun({0.5f, 1, 0.5f}, "bfg", none));
    put(133, 137, gun(kYellow, "gun", none, true, true));
    // The mission packs' monsters (a mod's game library sends them).
    const S carrier_l{"infantry/infatck1.wav", 0, 1, 0, 0};
    put(138, 138, gun(kYellow, "gun", carrier_l, true, true));
    put(152, 152, gun(kYellow, "gun", carrier_l, true, true));
    put(139, 139, gun(kYellow, "gun", none, true, true));
    put(153, 153, gun(kYellow, "gun", none, true, true));
    put(141, 141, gun(kYellow, "gun", infantry, true, true));
    put(142, 142, gun(kRocket, "rocket", {"chick/chkatck2.wav"}));
    put(143, 143, gun(kYellow, "blaster", soldier_bolt));
    const S green_bolt{"tank/tnkatck3.wav"};
    put(144, 144, gun(kGreen, "blaster", green_bolt));
    put(145, 145, gun(kGreen, "blaster", green_bolt));
    put(146, 146, gun(kGreen, "blaster", green_bolt));
    put(147, 147, gun(kRail, "rail", none));
    put(148, 148, gun({-1, -1, -1}, nullptr, {"weapons/disint2.wav"}));
    put(149, 149, gun(kGreen, "blaster", green_bolt));
    put(150, 150, gun(kRail, "rail", none));
    put(156, 164, gun(kGreen, "blaster", green_bolt));
    put(165, 175, gun(kGreen, "blaster", green_bolt));
    put(176, 182, gun(kGreen, "blaster", green_bolt));
    put(183, 190, gun(kGreen, "blaster", green_bolt));
    put(191, 191, gun(kRocket, "rocket", {"tank/rocket.wav"}));
    Q2Flash beam = gun(kYellow, nullptr, none);
    beam.radius = 300;
    beam.light_s = 0.2f;
    put(151, 151, beam);
    put(195, 210, beam);
    // The newer game's monsters (values past 210).
    put(211, 218, gun({1, 0.5f, 0.5f}, "blaster", {"weapons/rippfire.wav"}));
    put(219, 226, gun({0, 0, 1}, "blaster", {"weapons/hyprbf1a.wav"}));
    put(227, 227, gun(kYellow, "blaster", {"weapons/hyprbf1a.wav"}));
    put(228, 229, gun(kRail, "rail", none));
    put(230, 231, gun(kRail, "rail", none));
    put(232, 239, gun(kYellow, "gun", infantry, true, true));
    put(260, 260, gun(kYellow, "gun", infantry, true, true));
    put(240, 241, gun({0, 0, 1}, "gun", {"guncmdr/gcdratck2.wav"}));
    put(242, 247, gun(kOrange, "rocket", {"guncmdr/gcdratck3.wav"}));
    put(251, 251, t[39]);
    put(252, 252, t[41]);
    put(253, 253, t[43]);
    put(254, 254, t[211]);
    put(255, 255, t[219]);
    put(256, 259, gun(kOrange, "rocket", {"gunner/gunatck3.wav"}));
    put(261, 262, gun(kOrange, "rocket", {"gunner/gunatck3.wav"}));
    put(263, 263, t[62]);
    put(264, 264, t[145]);
    put(265, 276, gun(kYellow, "blaster", {"medic/medatck1.wav"}));
    put(277, 288, gun(kGreen, "blaster", green_bolt));
    for (size_t v = 0; v < t.size(); v++) {
      const ge::classic::Q2Muzzle at = ge::classic::q2_muzzle(static_cast<int>(v));
      t[v].ahead = at.ahead;
      t[v].right = at.right;
      t[v].up = at.up;
    }
    return t;
  }();
  return table;
}

}  // namespace

const Q2Flash* q2_player_flash(int value) {
  static const std::array<Q2Flash, 40> table = player_table();
  if (value < 0 || value >= static_cast<int>(table.size())) return nullptr;
  const Q2Flash& f = table[size_t(value)];
  return f.rgb[0] == 0 && f.rgb[1] == 0 && f.rgb[2] == 0 ? nullptr : &f;
}

const Q2Flash* q2_monster_flash(int value) {
  const std::array<Q2Flash, 289>& table = monster_table();
  if (value < 1 || value >= static_cast<int>(table.size())) return nullptr;
  const Q2Flash& f = table[size_t(value)];
  return f.rgb[0] == 0 && f.rgb[1] == 0 && f.rgb[2] == 0 ? nullptr : &f;
}

}  // namespace shooters_edge::server
