// Quake's weapons in Quake III Arena's slots (classic remix's `cr_items q1` there, the server's
// `sv_wear q1`, M65t): the wear's rows, clocks and hit set; on the server each slot fires at
// Quake's clock and takes Quake's rounds a shot; a nail meets a player in Quake's box (32 wide)
// where the game's own plasma goes by; and a rocket's own hit pushes by Quake's 8 a point.
//
// ge:summary Tests Quake's weapons fired in Quake III Arena's slots under classic remix
// ge:keywords test remix cr_items sv_wear q3 quake-weapons worn-arms worn-clock hit-set nail
// ge:keywords shot-box blow-push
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
  // Attack held for `ms`: the rounds of `weapon` spent.
  int hold(int weapon, int ms) {
    const int32_t had = g().clients[0].ps.ammo[weapon];
    const int32_t began = now();
    while (now() - began < ms) tick(sh::kButtonAttack, weapon);
    return had - g().clients[0].ps.ammo[weapon];
  }
};

}  // namespace

// The wear names Quake's weapon for each slot, its clock and its rounds, and Quake's hit set.
TEST(the_wear_holds_quakes_weapons_by_the_slot) {
  const sv::Q3Wear* wear = sv::q3_wear("q1");
  CHECK(wear != nullptr && sv::q3_wear("") == nullptr && sv::q3_wear("q3") == nullptr);
  if (wear == nullptr) return;
  CHECK(wear->hits == &sh::kQ1Hits && wear->clock.swings);
  CHECK(pf::remix_arms("q3", "q1") != nullptr && pf::remix_hits("q3", "q1") == &sh::kQ1Hits);
  struct Row {
    int weapon;
    pf::Fire fire;
    int refire_ms, cost;
  };
  const Row rows[] = {{gc::kQ3Gauntlet, pf::Fire::melee, 500, 0},
                      {gc::kQ3Machinegun, pf::Fire::pellets, 500, 1},
                      {gc::kQ3Shotgun, pf::Fire::pellets, 700, 2},
                      {gc::kQ3GrenadeLauncher, pf::Fire::grenade, 600, 1},
                      {gc::kQ3RocketLauncher, pf::Fire::rocket, 800, 1},
                      {gc::kQ3LightningGun, pf::Fire::beam, 100, 1},
                      {gc::kQ3Railgun, pf::Fire::spike, 100, 2},
                      {gc::kQ3PlasmaGun, pf::Fire::spike, 100, 1}};
  for (const Row& row : rows) {
    const pf::WeaponRow* arm = wear->arm[row.weapon];
    CHECK_MSG(arm != nullptr && arm->fire == row.fire, std::to_string(row.weapon));
    CHECK_MSG(wear->clock.refire_ms[row.weapon] == row.refire_ms, std::to_string(row.weapon));
    CHECK_MSG(wear->clock.cost[row.weapon] == row.cost, std::to_string(row.weapon));
  }
  CHECK(wear->arm[gc::kQ3Bfg] == nullptr && wear->clock.refire_ms[gc::kQ3Bfg] == 0);
}

// Held for three seconds each slot fires at Quake's clock and takes Quake's rounds a shot.
TEST(quakes_weapons_fire_at_their_own_clocks_in_the_arenas_slots) {
  Stage d("q1");
  CHECK(d.g().set.wear == sv::q3_wear("q1"));
  d.at[1] = {-250, 300, 24};  // Bo out of the line
  struct Case {
    int weapon, least, most;
  };
  // The shotgun 6 or 7 shells, the super shotgun 5 shots of 2, the nailguns 30 shots (the
  // super's of 2), the rocket launcher 4, the lightning gun 30 cells.
  const Case cases[] = {{gc::kQ3Machinegun, 6, 7},     {gc::kQ3Shotgun, 10, 10},
                        {gc::kQ3PlasmaGun, 29, 31},    {gc::kQ3Railgun, 58, 62},
                        {gc::kQ3RocketLauncher, 4, 4}, {gc::kQ3LightningGun, 29, 31}};
  for (const Case& c : cases) {
    d.take(c.weapon);
    const int spent = d.hold(c.weapon, 3000);
    CHECK_MSG(spent >= c.least && spent <= c.most,
              "weapon " + std::to_string(c.weapon) + " spent " + std::to_string(spent));
  }
}

// The axe swings on the press with nobody in reach, and cuts 20 from one who is.
TEST(the_axe_swings_on_the_press_and_cuts_in_reach) {
  Stage d("q1");
  d.at[1] = {-250 + 48, -250, 24};
  d.take(gc::kQ3Gauntlet);
  d.heal();
  d.tick(sh::kButtonAttack, gc::kQ3Gauntlet, 4);
  CHECK_MSG(d.lost() == 20, std::to_string(d.lost()));
  d.at[1] = {-250, 300, 24};
  d.tick(0, gc::kQ3Gauntlet, 120);
  const int32_t events = d.g().clients[0].ps.event_sequence;
  d.tick(sh::kButtonAttack, gc::kQ3Gauntlet, 4);
  CHECK(d.g().clients[0].ps.event_sequence > events);  // it fired at the air
}

// A nail past a player 15.5 units aside meets him in Quake's box (16 a side); the game's own
// plasma ball on the same line goes by its own (15 a side).
TEST(a_nail_meets_a_player_in_quakes_box_in_the_arena) {
  for (const char* wear : {"q1", ""}) {
    Stage d(wear);
    d.at[1] = {-50, -250 + 15.5f, 24};
    d.take(gc::kQ3Railgun);  // the super nailgun's slot: one barrel, on the aim
    if (*wear == 0) d.take(gc::kQ3PlasmaGun);
    d.heal();
    d.tick(sh::kButtonAttack, *wear ? gc::kQ3Railgun : gc::kQ3PlasmaGun, 2);
    d.tick(0, 0, 40);
    if (*wear)
      CHECK_MSG(d.lost() == 18, std::to_string(d.lost()));
    else
      CHECK_MSG(d.lost() == 0, std::to_string(d.lost()));
  }
}

// A rocket's own hit lands Quake's 100 to 120 and throws him by Quake's 8 a point.
TEST(quakes_rocket_pushes_by_its_hit_set_in_the_arena) {
  Stage d("q1");
  d.take(gc::kQ3RocketLauncher);
  d.heal();
  d.tick(sh::kButtonAttack, gc::kQ3RocketLauncher, 1);
  d.pushed = 0;
  d.tick(0, 0, 40);
  const float took = d.lost();
  CHECK_MSG(took >= 100 && took <= 120, std::to_string(took));
  CHECK_MSG(d.pushed > took * 8 - 60 && d.pushed <= took * 8 + 1, std::to_string(d.pushed));
}

// The super shotgun on its last shell fires the shotgun's six pellets.
TEST(a_super_shotgun_on_its_last_shell_is_a_shotgun) {
  Stage d("q1");
  d.at[1] = {-250 + 40, -250, 24};
  d.take(gc::kQ3Shotgun);
  d.g().clients[0].ps.ammo[gc::kQ3Shotgun] = 1;
  d.heal();
  d.tick(sh::kButtonAttack, gc::kQ3Shotgun, 2);
  CHECK_MSG(d.lost() > 0 && d.lost() <= 24, std::to_string(d.lost()));
  CHECK(d.g().clients[0].ps.ammo[gc::kQ3Shotgun] == 0);
}
