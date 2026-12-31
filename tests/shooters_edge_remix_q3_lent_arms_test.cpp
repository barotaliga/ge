// Return to Castle Wolfenstein's weapons, ammunition, armour and health in Quake III Arena's places
// (`cr_items rtcw` there, the server's `sv_wear rtcw`), from the lent rows at run time: each slot
// fires its row at the lender's pace, for its ammunition and its damage; the knife cuts when its
// swing lands, the fire burns on; boxes, armour and health give the lender's amounts; and with
// nothing lent the game keeps its own.
//
// ge:summary Tests another game's lent weapons and items in Quake III Arena's slots and places
// ge:keywords test remix cr_items sv_wear q3 rtcw lent-things q3_lent_wear flamethrower tesla
// ge:skill shooter testing
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "bsp/map.hpp"
#include "check.hpp"
#include "shooter/hit_rules.hpp"
#include "shooters_edge/classic/lent_things.hpp"
#include "shooters_edge/games/q3/defs/q3_body.hpp"
#include "shooters_edge/games/q3/defs/q3_items.hpp"
#include "shooters_edge/games/q3/defs/q3_worn_items.hpp"
#include "shooters_edge/games/q3/server/q3_lent_wear.hpp"
#include "shooters_edge/games/q3/server/q3_scenarios.hpp"
#include "shooters_edge/games/q3/server/q3_server.hpp"
#include "shooters_edge/games/q3/server/q3_worn_arms.hpp"
#include "shooters_edge/labs/lent_sample.hpp"
#include "shooters_edge/server/game_module.hpp"

namespace {

namespace gc = ge::classic;
namespace sh = ge::shooter;
namespace labs = shooters_edge::labs;
namespace sv = shooters_edge::server;

const gc::LentArm& row(std::string_view name) {
  return *gc::lent_named(labs::kLentSample.arms, name);
}

struct Slot {
  int weapon;
  std::string_view lent;
};
constexpr Slot kSlots[] = {{gc::kQ3Gauntlet, "knife"},     {gc::kQ3Machinegun, "luger"},
                           {gc::kQ3Shotgun, "mp40"},       {gc::kQ3GrenadeLauncher, "grenade"},
                           {gc::kQ3PlasmaGun, "fg42"},     {gc::kQ3RocketLauncher, "panzerfaust"},
                           {gc::kQ3LightningGun, "tesla"}, {gc::kQ3Railgun, "venom"}};

// The sample with the flamethrower standing in for the arc.
gc::LentThings with_fire() {
  static const std::vector<gc::LentArm> arms = [] {
    std::vector<gc::LentArm> a(labs::kLentSample.arms.begin(), labs::kLentSample.arms.end());
    std::erase_if(a, [](const gc::LentArm& r) { return r.name == "tesla"; });
    for (gc::LentArm& r : a)
      if (r.name == "flamethrower") r.name = "tesla";
    return a;
  }();
  gc::LentThings out = labs::kLentSample;
  out.arms = arms;
  return out;
}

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
  spec.brushes = std::shared_ptr<const ge::bsp::Map>(hall, &hall->map);
  return spec;
}

constexpr int32_t kFull = 10000;

// Anna (0) looks along +x at Bo (1), each put back at his place before every frame, on a server
// that plays with the lent things.
struct Stage {
  sv::RulesRunner r;
  uint32_t sequence = 0;
  sh::Vec3f at[2] = {{-250, -250, 24}, {-50, -250, 24}};

  explicit Stage(const gc::LentThings* things = &labs::kLentSample)
      : r(sv::q3_runner(sv::make_q3_server({}))) {
    sv::lend_things("rtcw", things);
    CHECK(r.console(things != nullptr ? "set sv_wear \"rtcw\"" : "set sv_wear \"nobody\""));
    std::string error;
    CHECK_MSG(r.start(hall_spec(), error), error);
    r.connect(0, "Anna", false, false);
    r.connect(1, "Bo", false, false);
    tick(0, 0, 8);
    gc::Q3PlayerState& ps = g().clients[0].ps;
    for (int w = gc::kQ3Gauntlet; w <= gc::kQ3Bfg; ++w) {
      ps.stats[gc::kQ3StatWeapons] |= 1 << w;
      ps.ammo[w] = w == gc::kQ3Gauntlet ? -1 : 50;
    }
  }
  sv::Q3Game& g() const { return sv::q3_of(r)->game; }
  gc::Q3PlayerState& anna() const { return g().clients[0].ps; }
  void put(int n) {
    sv::Q3Game& game = g();
    sv::Q3Ent& e = game.ents[n];
    gc::Q3PlayerState& ps = game.clients[n].ps;
    sv::q3_unlink(game.space, e);
    gc::q3_put(ps.origin, at[n]);
    ps.velocity[0] = ps.velocity[1] = ps.velocity[2] = 0;
    for (int32_t& turned : ps.delta_angles) turned = 0;
    e.r.origin = at[n];
    sv::q3_link(game.space, e);
  }
  void heal() {
    g().ents[1].health = kFull;
    g().clients[1].ps.stats[gc::kQ3StatHealth] = kFull;
    g().clients[1].ps.stats[gc::kQ3StatArmor] = 0;
    g().clients[1].ps.stats[gc::kQ3StatMaxHealth] = kFull;
  }
  int32_t lost() const { return kFull - g().ents[1].health; }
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
  void take(int weapon) { tick(0, weapon, 120); }
  // One shot of `weapon`, and what flew landed: Bo's loss.
  int32_t one_shot(int weapon) {
    take(weapon);
    heal();
    tick(sh::kButtonAttack, weapon, 1);
    tick(0, weapon, 60);
    return lost();
  }
};

gc::Q3PlayerState fresh() {
  gc::Q3PlayerState ps{};
  ps.stats[gc::kQ3StatMaxHealth] = 100;
  ps.stats[gc::kQ3StatHealth] = 100;
  return ps;
}

bool take(gc::Q3PlayerState& ps, const char* name) {
  sv::lend_things("rtcw", &labs::kLentSample);
  const gc::Q3WornItems* worn = sv::q3_wear("rtcw")->items;
  const int32_t item = gc::q3_find_item(name, true);
  if (!gc::q3_can_grab(gc::kQ3GameFreeForAll, item, false, ps, 0, worn)) return false;
  int32_t health = ps.stats[gc::kQ3StatHealth];
  gc::Q3Pickup how;
  how.worn = worn;
  gc::q3_pick_up(ps, health, item, how);
  ps.stats[gc::kQ3StatHealth] = health;
  return true;
}

}  // namespace

// Eight slots hold one of the lender's each, at its pace and cost; the ninth stays the game's.
TEST(each_slot_holds_one_of_the_lenders) {
  sv::lend_things("rtcw", &labs::kLentSample);
  const sv::Q3Wear* wear = sv::q3_wear("rtcw");
  CHECK(wear != nullptr);
  if (wear == nullptr) return;
  CHECK(wear->by_row && wear->hits == &sh::kQ3Hits && wear->items != nullptr);
  for (const Slot& s : kSlots) {
    const gc::LentArm* arm = sv::q3_lent_arm(wear, s.weapon);
    CHECK_MSG(arm != nullptr && arm->name == s.lent, std::string(s.lent));
    if (arm == nullptr) continue;
    CHECK_MSG(wear->arm[s.weapon]->view == arm->held, std::string(s.lent));
    CHECK_MSG(wear->clock.refire_ms[s.weapon] == std::lround(arm->refire_s * 1000),
              std::string(s.lent));
    CHECK_MSG(wear->clock.cost[s.weapon] == arm->cost, std::string(s.lent));
  }
  CHECK(wear->arm[gc::kQ3Bfg] == nullptr && sv::q3_lent_arm(wear, gc::kQ3Bfg) == nullptr);
}

// A game that lends nothing is no wear, and the server plays its own.
TEST(nothing_lent_leaves_the_game_its_own) {
  Stage d(nullptr);
  CHECK(sv::q3_wear("nobody") == nullptr);
  CHECK(d.g().set.wear == nullptr && d.g().set.worn_items == nullptr);
}

// On the server each shot takes what its row says from who it meets, and what it costs.
TEST(a_shot_does_the_lenders_damage) {
  for (const Slot& s : kSlots) {
    const gc::LentArm& arm = row(s.lent);
    if (arm.shot == gc::LentShot::blade || arm.shot == gc::LentShot::grenade) continue;
    Stage d;  // each his own: a rocket's blast reaches who fired it
    d.at[1] = {arm.shot == gc::LentShot::rounds ? -250.0f + 48 : -50.0f, -250, 24};
    const int32_t had = d.anna().ammo[s.weapon];
    const int32_t lost = d.one_shot(s.weapon);
    CHECK_MSG(lost == static_cast<int32_t>(arm.damage),
              std::string(s.lent) + " " + std::to_string(lost));
    CHECK_MSG(d.anna().ammo[s.weapon] == had - arm.cost, std::string(s.lent));
  }
}

// Every round's end carries the slot its weapon is worn in, so a window knows whose it was.
TEST(a_rounds_end_names_its_slot) {
  for (const Slot& s : {Slot{gc::kQ3Machinegun, "luger"}, Slot{gc::kQ3Railgun, "venom"}})
    for (const bool body : {true, false}) {
      Stage d;
      d.at[1] = {-202, body ? -250.0f : 250.0f, 24};
      d.take(s.weapon);
      d.heal();
      d.tick(sh::kButtonAttack, s.weapon, 1);
      d.tick(0, s.weapon, 4);
      const int32_t event =
          int32_t{gc::kQ3KindEvents} + (body ? gc::kQ3EvBulletHitFlesh : gc::kQ3EvBulletHitWall);
      int found = 0;
      for (const sv::Q3Ent& e : d.g().ents) {
        if (!e.in_use || (e.s.type & ~gc::kQ3EventBits) != event) continue;
        CHECK_MSG(e.s.weapon == s.weapon, std::to_string(e.s.weapon));
        found++;
      }
      CHECK_MSG(found > 0, std::string(s.lent) + (body ? " on a body" : " on a wall"));
    }
}

// Held down, a gun fires at the lender's pace.
TEST(a_gun_fires_at_the_lenders_pace) {
  Stage d;
  for (const Slot& s : {Slot{gc::kQ3Machinegun, "luger"}, Slot{gc::kQ3Railgun, "venom"}}) {
    d.take(s.weapon);
    d.anna().ammo[s.weapon] = 200;
    const int32_t began = d.g().level.time;
    d.tick(sh::kButtonAttack, s.weapon, 150);
    const double held = d.g().level.time - began;
    const double shots = 200 - d.anna().ammo[s.weapon];
    const double due = held / (row(s.lent).refire_s * 1000);
    CHECK_MSG(std::fabs(shots - due) <= 1 + due * 0.06,
              std::string(s.lent) + " " + std::to_string(shots) + " of " + std::to_string(due));
    d.tick(0, s.weapon, 60);
  }
}

// The knife cuts once a swing, when the swing lands and not before.
TEST(the_knife_cuts_when_its_swing_lands) {
  Stage d;
  d.at[1] = {-250 + 40, -250, 24};
  d.take(gc::kQ3Gauntlet);
  d.heal();
  const gc::LentArm& knife = row("knife");
  const int32_t began = d.g().level.time;
  d.tick(sh::kButtonAttack, gc::kQ3Gauntlet, 1);
  const auto due = static_cast<int32_t>(std::lround(knife.life_s * 1000));
  int32_t landed = 0;
  for (int k = 0; k < 40; ++k) {
    d.tick(0, gc::kQ3Gauntlet);
    if (landed == 0 && d.lost() > 0) landed = d.g().level.time - began;
  }
  CHECK_MSG(d.lost() == static_cast<int32_t>(knife.damage), std::to_string(d.lost()));
  CHECK_MSG(landed >= due - 20 && landed <= due + 80, std::to_string(landed));
  d.at[1] = {-250 + 120, -250, 24};
  CHECK(d.one_shot(gc::kQ3Gauntlet) == 0);  // out of its reach
}

// What is thrown flies at the lender's speed and a grenade goes off at the lender's fuse.
TEST(what_flies_goes_by_its_row) {
  for (const Slot& s :
       {Slot{gc::kQ3GrenadeLauncher, "grenade"}, Slot{gc::kQ3RocketLauncher, "panzerfaust"}}) {
    Stage d;
    d.at[1] = {-250, 300, 24};
    d.take(s.weapon);
    d.tick(sh::kButtonAttack, s.weapon, 1);
    const auto flying = [&]() -> const sv::Q3Ent* {
      for (const sv::Q3Ent& e : d.g().ents)
        if (e.in_use && e.s.type == gc::kQ3KindMissile) return &e;
      return nullptr;
    };
    const sv::Q3Ent* e = flying();
    CHECK_MSG(e != nullptr, std::string(s.lent));
    if (e == nullptr) continue;
    const float* v = e->s.pos.delta;
    const float speed = std::sqrt(v[0] * v[0] + v[1] * v[1]);
    const float rise = s.weapon == gc::kQ3GrenadeLauncher ? row(s.lent).rise : 0;
    CHECK_MSG(std::fabs(v[2] - rise) < 2, std::string(s.lent) + " up " + std::to_string(v[2]));
    CHECK_MSG(std::fabs(speed - row(s.lent).speed) < 2,
              std::string(s.lent) + " " + std::to_string(speed));
    if (s.weapon != gc::kQ3GrenadeLauncher) continue;
    const int32_t began = d.g().level.time;
    while (flying() != nullptr && d.g().level.time - began < 5000) d.tick(0, 0);
    const int32_t flew = d.g().level.time - began;
    CHECK_MSG(std::abs(flew - std::lround(row(s.lent).life_s * 1000)) < 120, std::to_string(flew));
  }
}

// The fire reaches who stands before the nozzle and goes on burning on him after it is let go.
TEST(the_fire_burns_on) {
  static const gc::LentThings fire = with_fire();
  Stage d(&fire);
  d.at[1] = {-250 + 120, -250, 24};
  d.take(gc::kQ3LightningGun);
  d.heal();
  d.tick(sh::kButtonAttack, gc::kQ3LightningGun, 60);
  const int32_t held = d.lost();
  CHECK_MSG(held > 0, std::to_string(held));
  CHECK(d.anna().ammo[gc::kQ3LightningGun] < 50);
  const auto alight = [&] { return (d.g().clients[1].ps.entity_flags & gc::kQ3EfAlight) != 0; };
  CHECK(alight());  // his body's flames, which every player sees
  d.tick(0, gc::kQ3LightningGun, 80);
  CHECK_MSG(d.lost() > held, std::to_string(d.lost()) + " after " + std::to_string(held));
}

// Boxes, armour and health give the lender's amounts, up to the lender's most.
TEST(items_give_the_lenders_amounts) {
  const gc::LentThings& t = labs::kLentSample;
  gc::Q3PlayerState ps = fresh();
  CHECK(take(ps, "ammo_shells"));
  const gc::LentAmmo& rounds = *gc::lent_named(t.ammo, "9mm");
  CHECK(ps.ammo[gc::kQ3Shotgun] == rounds.box);
  for (int k = 0; k < 60; ++k) take(ps, "ammo_shells");
  CHECK(ps.ammo[gc::kQ3Shotgun] == rounds.most);
  CHECK(take(ps, "weapon_shotgun") || ps.ammo[gc::kQ3Shotgun] == rounds.most);

  ps = fresh();
  const gc::LentArmour& helmet = *gc::lent_named(t.armour, "helmet");
  const gc::LentArmour& jacket = *gc::lent_named(t.armour, "flak_jacket");
  CHECK(take(ps, "item_armor_combat"));
  CHECK(ps.stats[gc::kQ3StatArmor] == helmet.points);
  CHECK(take(ps, "item_armor_body"));
  const int32_t most = std::max(helmet.most, jacket.most);
  CHECK(ps.stats[gc::kQ3StatArmor] == std::min(most, helmet.points + jacket.points));
  for (int k = 0; k < 10; ++k) take(ps, "item_armor_body");
  CHECK(ps.stats[gc::kQ3StatArmor] == most);

  ps = fresh();
  ps.stats[gc::kQ3StatHealth] = 20;
  CHECK(take(ps, "item_health"));
  CHECK(ps.stats[gc::kQ3StatHealth] ==
        std::min(100, 20 + gc::lent_named(t.health, "health_medium")->points));
}
