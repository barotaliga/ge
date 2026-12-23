// Quake II's weapons in Quake III Arena's slots (classic remix's `cr_items q2` there, the
// server's `sv_wear q2`, M65t): the wear's rows, clocks and hit set; on the server each slot fires
// at Quake II's clock and takes its rounds a shot, the chaingun winding up to three bullets; a
// hit pushes by the weapon's own knockback (the blaster's bolt 1, the rail 200, a rocket's own
// hit none), 2.5 units a second a point.
//
// ge:summary Tests Quake II's weapons fired in Quake III Arena's slots under classic remix
// ge:keywords test remix cr_items sv_wear q3 quake2-weapons worn-arms worn-clock hit-set knockback
// ge:keywords chaingun blaster railgun
// ge:skill shooter testing
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "brush/map.hpp"
#include "check.hpp"
#include "shooter/hit_rules.hpp"
#include "shooters_edge/profiles/arsenal.hpp"
#include "shooters_edge/profiles/remix_arsenal.hpp"
#include "shooters_edge/q2/defs/q2_arms.hpp"
#include "shooters_edge/q3/server/q3_scenarios.hpp"
#include "shooters_edge/q3/server/q3_server.hpp"
#include "shooters_edge/q3/server/q3_worn_arms.hpp"

namespace {

namespace gc = ge::classic;
namespace sh = ge::shooter;
namespace pf = shooters_edge::profiles;
namespace sv = shooters_edge::server;

sv::MapSpec hall_spec() {
  static const std::shared_ptr<sv::Q3ScenarioHall> hall = [] {
    std::string error;
    std::shared_ptr<sv::Q3ScenarioHall> made = sv::q3_scenario_hall(&error);
    CHECK_MSG(made != nullptr, error);
    return made;
  }();
  sv::MapSpec spec;
  spec.name = "hall";
  spec.entities = std::string(sv::q3_scenario_entities());
  spec.brushes = std::shared_ptr<const ge::brush::Map>(hall, &hall->map);
  return spec;
}

constexpr float kFull = 10000;

// Anna (0) and Bo (1) in the hall on a server wearing `wear`'s weapons, each put back at his
// place before every frame; Anna looks along +x with every weapon and rounds for each.
struct Stage {
  sv::RulesRunner r;
  uint32_t sequence = 0;
  sh::Vec3f at[2] = {{-250, -250, 24}, {-50, -250, 24}};
  float pushed = 0;  // the most speed along +x a frame left Bo

  explicit Stage(const char* wear) : r(sv::q3_runner(sv::make_q3_server({}))) {
    CHECK(r.console(std::string("set sv_wear \"") + wear + "\""));
    std::string error;
    CHECK_MSG(r.start(hall_spec(), error), error);
    r.connect(0, "Anna", false, false);
    r.connect(1, "Bo", false, false);
    tick(0, 0, 8);
    gc::Q3PlayerState& ps = g().clients[0].ps;
    for (int w = gc::kQ3Gauntlet; w <= gc::kQ3Bfg; ++w) {
      ps.stats[gc::kQ3StatWeapons] |= 1 << w;
      ps.ammo[w] = w == gc::kQ3Gauntlet ? -1 : 150;  // the first weapon never runs out
    }
  }
  sv::Q3Game& g() const { return sv::q3_of(r)->game; }
  int32_t now() const { return g().level.time; }
  void put(int n) {
    sv::Q3Game& game = g();
    sv::Q3Ent& e = game.ents[n];
    gc::Q3PlayerState& ps = game.clients[n].ps;
    if (n == 1) pushed = std::max(pushed, ps.velocity[0]);
    sv::q3_unlink(game.space, e);
    gc::q3_put(ps.origin, at[n]);
    ps.velocity[0] = ps.velocity[1] = ps.velocity[2] = 0;
    for (int32_t& turned : ps.delta_angles) turned = 0;  // the view is the command's own
    e.r.origin = at[n];
    sv::q3_link(game.space, e);
  }
  void heal() {
    g().ents[1].health = static_cast<int32_t>(kFull);
    g().clients[1].ps.stats[gc::kQ3StatHealth] = static_cast<int32_t>(kFull);
    g().clients[1].ps.stats[gc::kQ3StatArmor] = 0;
    g().clients[1].ps.stats[gc::kQ3StatMaxHealth] = static_cast<int32_t>(kFull);  // no decay
  }
  float lost() const { return kFull - static_cast<float>(g().ents[1].health); }
  void tick(uint8_t buttons, int weapon, int frames = 1) {
    for (int f = 0; f < frames; ++f) {
      put(0);
      put(1);
      sh::Packet packets[2];
      ++sequence;
      for (int c = 0; c < 2; ++c) {
        packets[c].client = c;
        packets[c].sequence = sequence;
        sh::MoveCmd cmd;
        cmd.msec = 13;
        if (c == 0) {
          cmd.buttons = buttons;
          cmd.impulse = static_cast<uint8_t>(weapon);
        }
        for (sh::MoveCmd& held : packets[c].cmds) held = cmd;
      }
      r.frame(packets, 2);
    }
  }
  // Anna brings `weapon` up and lets its clock run out.
  void take(int weapon) { tick(0, weapon, 120); }
  // The BFG's ball in flight, or null.
  const sv::Q3Ent* ball() const {
    for (const sv::Q3Ent& e : g().ents)
      if (e.s.type == gc::kQ3KindMissile && e.s.weapon == gc::kQ3Bfg) return &e;
    return nullptr;
  }
  // Attack held for `ms`: the rounds of `weapon` spent.
  int hold(int weapon, int ms) {
    const int32_t had = g().clients[0].ps.ammo[weapon];
    const int32_t began = now();
    while (now() - began < ms) tick(sh::kButtonAttack, weapon);
    return had - g().clients[0].ps.ammo[weapon];
  }
};

}  // namespace

// The wear names Quake II's weapon for each slot, its clock and its rounds, and its hit set.
TEST(the_wear_holds_quake_twos_weapons_by_the_slot) {
  const sv::Q3Wear* wear = sv::q3_wear("q2");
  CHECK(wear != nullptr && wear != sv::q3_wear("q1"));
  if (wear == nullptr) return;
  CHECK(wear->hits == &sh::kQ2Hits && wear->clock.swings);
  CHECK(pf::remix_arms("q3", "q2") != nullptr && pf::remix_hits("q3", "q2") == &sh::kQ2Hits);
  struct Row {
    int weapon;
    gc::Q2ArmId arm;
    int refire_ms, cost;
  };
  const Row rows[] = {{gc::kQ3Gauntlet, gc::Q2ArmId::blaster, 500, 0},
                      {gc::kQ3Machinegun, gc::Q2ArmId::machinegun, 100, 1},
                      {gc::kQ3Shotgun, gc::Q2ArmId::super_shotgun, 1200, 2},
                      {gc::kQ3GrenadeLauncher, gc::Q2ArmId::grenade_launcher, 1200, 1},
                      {gc::kQ3RocketLauncher, gc::Q2ArmId::rocket_launcher, 900, 1},
                      {gc::kQ3LightningGun, gc::Q2ArmId::chaingun, 100, 1},
                      {gc::kQ3Railgun, gc::Q2ArmId::railgun, 1600, 1},
                      {gc::kQ3PlasmaGun, gc::Q2ArmId::hyperblaster, 100, 1},
                      {gc::kQ3Bfg, gc::Q2ArmId::bfg, 2500, sv::kQ3WornBfgCost}};
  for (const Row& row : rows) {
    const pf::WeaponRow* arm = wear->arm[row.weapon];
    CHECK_MSG(arm != nullptr && sv::q3_worn_q2_id(*arm) == row.arm, std::to_string(row.weapon));
    CHECK_MSG(wear->clock.refire_ms[row.weapon] == row.refire_ms, std::to_string(row.weapon));
    CHECK_MSG(wear->clock.cost[row.weapon] == row.cost, std::to_string(row.weapon));
  }
}

// What a bot aiming them reads of each worn slot's shot: the bolts fly, the rail and the bullets
// hit at once, the grenade falls on its fuse and the blasts reach their own radius.
TEST(a_bot_reads_quake_twos_shots_by_the_slot) {
  const sv::Q3Wear* wear = sv::q3_wear("q2");
  if (wear == nullptr) return;
  struct Row {
    int weapon;
    float speed, radius;
    int damage;
    bool falls;
  };
  const Row rows[] = {
      {gc::kQ3Gauntlet, gc::kQ2BoltSpeed, 0, 15, false},
      {gc::kQ3Machinegun, 0, 0, 8, false},
      {gc::kQ3GrenadeLauncher, gc::kQ2GrenadeSpeed, gc::kQ2GrenadeRadius, 120, true},
      {gc::kQ3RocketLauncher, gc::kQ2RocketSpeed, gc::kQ2RocketRadius, 100, false},
      {gc::kQ3Railgun, 0, 0, 100, false},
      {gc::kQ3PlasmaGun, gc::kQ2BoltSpeed, 0, 15, false},
      {gc::kQ3Bfg, gc::kQ2BfgSpeed, gc::kQ2BfgRadius, 200, false}};
  for (const Row& row : rows) {
    const pf::WeaponRow* arm = wear->arm[row.weapon];
    if (arm == nullptr) continue;
    const sv::Q3WornShot shot = sv::q3_worn_shot(*arm);
    CHECK_MSG(shot.speed == row.speed && shot.radius == row.radius, std::to_string(row.weapon));
    CHECK_MSG(shot.damage == row.damage && shot.falls == row.falls, std::to_string(row.weapon));
  }
}

// Held for three seconds each slot fires at Quake II's clock and takes its rounds a shot.
TEST(quake_twos_weapons_fire_at_their_own_clocks_in_the_arenas_slots) {
  Stage d("q2");
  CHECK(d.g().set.wear == sv::q3_wear("q2"));
  d.at[1] = {-250, 300, 24};  // Bo out of the line
  struct Case {
    int weapon, least, most;
  };
  // The machinegun and the hyperblaster 30 shots, the super shotgun 3 of 2 shells, the rocket
  // launcher 4, the railgun 2; the chaingun's 30 shots are 5 of one bullet, 5 of two and 20 of
  // three.
  const Case cases[] = {{gc::kQ3Machinegun, 29, 31},   {gc::kQ3Shotgun, 6, 6},
                        {gc::kQ3PlasmaGun, 29, 31},    {gc::kQ3Railgun, 2, 2},
                        {gc::kQ3RocketLauncher, 4, 4}, {gc::kQ3LightningGun, 72, 78}};
  for (const Case& c : cases) {
    d.take(c.weapon);
    const int spent = d.hold(c.weapon, 3000);
    CHECK_MSG(spent >= c.least && spent <= c.most,
              "weapon " + std::to_string(c.weapon) + " spent " + std::to_string(spent));
  }
}

// The blaster fires from the gauntlet's slot with no rounds: its bolt takes 15 and pushes by
// its knockback of 1.
TEST(the_blasters_bolt_flies_from_the_gauntlets_slot) {
  Stage d("q2");
  d.take(gc::kQ3Gauntlet);
  d.heal();
  d.tick(sh::kButtonAttack, gc::kQ3Gauntlet, 1);
  d.pushed = 0;
  d.tick(0, 0, 40);
  CHECK_MSG(d.lost() == 15, std::to_string(d.lost()));
  CHECK_MSG(d.pushed > 0 && d.pushed <= 2.6f, std::to_string(d.pushed));
  CHECK(d.g().clients[0].ps.ammo[gc::kQ3Gauntlet] == -1);
}

// The rail takes 100 and throws him by its knockback of 200, 2.5 a point: twice what its
// damage would.
TEST(quake_twos_rail_pushes_by_its_own_knockback) {
  Stage d("q2");
  d.take(gc::kQ3Railgun);
  d.heal();
  d.pushed = 0;
  d.tick(sh::kButtonAttack, gc::kQ3Railgun, 1);
  d.tick(0, 0, 4);
  CHECK_MSG(d.lost() == 100, std::to_string(d.lost()));
  CHECK_MSG(d.pushed > 440 && d.pushed <= 501, std::to_string(d.pushed));
}

// A rocket's own hit lands 100 to 120 and does not push the one it met (its blast spares him).
TEST(quake_twos_rocket_lands_without_a_push) {
  Stage d("q2");
  d.take(gc::kQ3RocketLauncher);
  d.heal();
  d.tick(sh::kButtonAttack, gc::kQ3RocketLauncher, 1);
  d.pushed = 0;
  d.tick(0, 0, 40);
  const float took = d.lost();
  CHECK_MSG(took >= 100 && took <= 120, std::to_string(took));
  CHECK_MSG(d.pushed < 5, std::to_string(d.pushed));
}

// The super shotgun on its last shell fires one half: ten pellets of 6 at most.
TEST(quake_twos_super_shotgun_on_its_last_shell_fires_one_half) {
  Stage d("q2");
  d.at[1] = {-250 + 40, -250, 24};
  d.take(gc::kQ3Shotgun);
  d.heal();
  d.tick(sh::kButtonAttack, gc::kQ3Shotgun, 2);
  const float both = d.lost();
  CHECK_MSG(both > 60 && both <= 120, std::to_string(both));
  d.take(gc::kQ3Shotgun);
  d.g().clients[0].ps.ammo[gc::kQ3Shotgun] = 1;
  d.heal();
  d.tick(sh::kButtonAttack, gc::kQ3Shotgun, 2);
  CHECK_MSG(d.lost() > 0 && d.lost() <= 60, std::to_string(d.lost()));
  CHECK(d.g().clients[0].ps.ammo[gc::kQ3Shotgun] == 0);
}

// The BFG's ball leaves 0.8 s after the press, a box of its rounds spent on the press; it hits
// Bo 200 ahead for 200, its lasers strike him on the way and its burst hurts him again.
TEST(quake_twos_bfg_ball_leaves_after_its_charge_and_bursts) {
  Stage d("q2");
  d.take(gc::kQ3Bfg);
  d.heal();
  const int32_t pressed = d.now();
  d.tick(sh::kButtonAttack, gc::kQ3Bfg, 1);
  CHECK(d.g().clients[0].ps.ammo[gc::kQ3Bfg] == 150 - sv::kQ3WornBfgCost);
  int32_t left = -1;
  while (d.now() - pressed < 1500 && left < 0) {
    d.tick(0, 0);
    if (d.ball() != nullptr) left = d.now() - pressed;
  }
  CHECK_MSG(left >= 750 && left <= 900, std::to_string(left));
  CHECK(d.lost() == 0);  // nothing reached him while it charged
  d.tick(0, 0, 60);
  CHECK(d.ball() == nullptr);
  const float took = d.lost();
  CHECK_MSG(took > 350 && took < 420, std::to_string(took));
  CHECK(d.g().ents[0].health > 90);  // its owner is spared
}

// Its lasers strike a player beside its line 5 a tenth of a second while the ball flies past.
TEST(quake_twos_bfg_lasers_strike_beside_its_line) {
  Stage d("q2");
  d.at[1] = {-100, -100, 24};
  d.take(gc::kQ3Bfg);
  d.heal();
  d.tick(sh::kButtonAttack, gc::kQ3Bfg, 1);
  while (d.ball() == nullptr) d.tick(0, 0);
  float flying = 0;
  while (d.ball() != nullptr) {
    flying = d.lost();
    d.tick(0, 0);
  }
  CHECK_MSG(flying >= 10 && static_cast<int>(flying) % gc::kQ2BfgLaserDm == 0,
            std::to_string(flying));
}

// A tap fires the chaingun's burst on: a bullet a step for its nine steps before the spin (two a
// step for the last five only while held), the clock running on after attack is let go.
TEST(quake_twos_chaingun_tapped_fires_its_burst_on) {
  Stage d("q2");
  d.at[1] = {-250, 300, 24};  // Bo out of the line
  d.take(gc::kQ3LightningGun);
  const int32_t had = d.g().clients[0].ps.ammo[gc::kQ3LightningGun];
  d.tick(sh::kButtonAttack, gc::kQ3LightningGun, 1);
  d.tick(0, 0, 120);
  const int spent = had - d.g().clients[0].ps.ammo[gc::kQ3LightningGun];
  CHECK_MSG(spent == 9, std::to_string(spent));
}

// Held into its round of three bullets and let go, it fires to the end of the round and spins
// down for a second before it fires again.
TEST(quake_twos_chaingun_spins_down_before_it_fires_again) {
  Stage d("q2");
  d.at[1] = {-250, 300, 24};
  d.take(gc::kQ3LightningGun);
  d.hold(gc::kQ3LightningGun, 1600);
  const sv::Q3Client& c = d.g().clients[0];
  int frames = 0;
  while (c.worn_run != 0 && frames++ < 200) d.tick(0, 0);
  CHECK_MSG(c.worn_run == 0 && c.ps.weapon_time > 800, std::to_string(c.ps.weapon_time));
  CHECK(d.hold(gc::kQ3LightningGun, 700) == 0);
  CHECK(d.hold(gc::kQ3LightningGun, 800) > 0);
}

// Each slot carries Quake II's own files, which Quake III Arena's window draws and plays in its
// place (q3/client/q3_worn_things.hpp): the view model, the fire, the model it is held as.
TEST(quake_twos_weapons_carry_their_own_files_by_the_slot) {
  const sv::Q3Wear* wear = sv::q3_wear("q2");
  if (wear == nullptr) return;
  const pf::WeaponRow& rail = *wear->arm[gc::kQ3Railgun];
  CHECK(rail.view == "models/weapons/v_rail/tris.md2" && rail.fire_sound == "weapons/railgf1a.wav");
  CHECK(rail.pickup == "models/weapons/g_rail/tris.md2");
  const pf::WeaponRow& rocket = *wear->arm[gc::kQ3RocketLauncher];
  CHECK(rocket.missile == "models/objects/rocket/tris.md2" &&
        rocket.blast_sound == gc::kQ2RocketBoom);
  for (int w = gc::kQ3Gauntlet; w <= gc::kQ3Bfg; ++w)
    CHECK_MSG(wear->arm[w]->view.ends_with("tris.md2"), std::to_string(w));
}

// The view model's frame: at rest on its first idle frame; a shot plays its fire frames, ten a
// second; a weapon that fires as it is held goes round them while it does.
TEST(quake_twos_view_models_rest_and_fire_on_their_own_frames) {
  const sv::Q3Wear* wear = sv::q3_wear("q2");
  if (wear == nullptr) return;
  const pf::WeaponRow& rail = *wear->arm[gc::kQ3Railgun];
  const gc::Q2ArmFrames& f = gc::q2_arm(gc::Q2ArmId::railgun).frames;
  CHECK(sv::q3_worn_view_frame(rail, -1, false, 0, 60) == f.last_fire + 1);
  CHECK(sv::q3_worn_view_frame(rail, 0, true, 0, 60) == f.last_activate + 1);
  CHECK(sv::q3_worn_view_frame(rail, 250, false, 0, 60) == f.last_activate + 3);
  CHECK(sv::q3_worn_view_frame(rail, 5000, false, 0, 60) == f.last_fire + 1);
  const pf::WeaponRow& chain = *wear->arm[gc::kQ3LightningGun];
  const gc::Q2ArmFrames& g = gc::q2_arm(gc::Q2ArmId::chaingun).frames;
  const int round = g.last_fire - g.last_activate;
  CHECK(sv::q3_worn_view_frame(chain, 0, true, 100 * round, 70) == g.last_activate + 1);
  // A frame the model lacks is its first.
  CHECK(sv::q3_worn_view_frame(rail, -1, false, 0, 4) == 0);
}
