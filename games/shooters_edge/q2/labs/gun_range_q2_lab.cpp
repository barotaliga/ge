// LAB `gun-range-q2`: do Quake II's guns fire as Quake II's do? Its deathmatch rules run on the
// shooter's gun range (shooter/gun_range.hpp): each gun is held on a wall 1900 units off and then
// on a body, and its rounds, rate, muzzle, spread and damage are laid beside the game's own, read
// off the game firing. The aim is level and due east, whole degrees on purpose: the game cuts a
// bullet's way to whole degrees, ours does not yet (docs/goals/M77er.md), and at a whole degree the
// two are the same.
//
// ge:summary Lab: Quake II's guns on the range: rounds, rate, spread, damage beside the game's own
// ge:keywords lab gun-range q2 weapons spread rate-of-fire chaingun hyperblaster compare-original
// ge:skill shooter labs
// ge:test tests/shooter_gun_range_test.cpp
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "brush/map.hpp"
#include "lab/lab.hpp"
#include "shooter/gun_range.hpp"
#include "shooter/labs/gun_range_report.hpp"
#include "shooters_edge/q2/server/q2_fight.hpp"
#include "shooters_edge/q2/server/q2_server.hpp"

namespace {

namespace gl = ge::lab;
namespace sh = ge::shooter;
namespace sv = shooters_edge::server;

constexpr float kFour = 4000.0f / sh::kRangeWall;  // 4 units at the wall, thousandths
// A grenade's 200 up for 600 ahead, from 8 before the eye and 8 below it.
constexpr float kLob = (sh::kRangeWall - 8) / 3 - 8;

// The game's own, the shots leaving 8 to the right of the eye and 8 below it. A spread of s units
// either way at the line's end 8192 off falls evenly: s / √3 from its middle. The machinegun and
// the chaingun fire at 300 and 500; the shotgun 500 and 500; the super shotgun two halves of 1000
// and 500 turned 5 degrees each way. The machinegun's own kick shakes its aim up to 0.7 degrees
// either way; the chaingun's muzzle and the hyperblaster's wander by 4 units.
const std::vector<sh::RangeGun> kGuns = {
    {"Blaster", {9, 1, 0.5f, 8, -8, 0, 0, 0, 0, 15, 15}, "measured"},
    {"Shotgun", {48, 12, 1.2f, 8, -8, 61, 61, 35.2f, 35.2f, 48, 48}, "measured"},
    {"Super Shotgun", {80, 20, 1.2f, 8, -8, 212, 62, 112.5f, 35.5f, 120, 120}, "measured"},
    {"Machinegun", {44, 1, 0.1f, 8, -8, 48.8f, 61, 22.3f, 35.2f, 8, 8}, "measured"},
    {"Chaingun", {119, 2.88f, 0.1f, 7, -8, 38.7f, 63.1f, 21.2f, 35.3f, 6, 18}, "measured"},
    {"Grenade Launcher", {4, 1, 1.2f, 8, kLob, 16.7f, 16.7f, 9.6f, 9.6f, 100, 120}, "measured"},
    {"Rocket Launcher", {5, 1, 0.9f, 8, -8, 0, 0, 0, 0, 100, 120}, "measured"},
    {"HyperBlaster", {44, 1, 0.1f, 8, -8, 0, kFour, 0, kFour * 0.7071f, 15, 15}, "measured"},
    {"Railgun", {3, 1, 1.6f, 7, -8, 0, 0, 0, 0, 100, 100}, "measured"},
    {"BFG10K", {2, 1, 2.5f, 8, -8, 0, 0, 0, 0, 0, 0}, "measured"},
};

struct Range {
  sv::RulesRunner r;
  std::shared_ptr<const ge::brush::Map> map;
  uint32_t sequence = 0;
  bool body = false;
  int gun = 0;

  sv::Q2Server& s() const { return *sv::q2_of(r); }
};

constexpr float kBodyHealth = 5000;

void put(sv::Q2Player& p, sh::Vec3f at) {
  for (int k = 0; k < 3; k++) {
    p.move.origin[k] = static_cast<int32_t>(at[k] * 8);
    p.move.velocity[k] = 0;
  }
}

// The player on his mark, his gun stocked, the body out of the way or in it, both whole.
void place(Range& r) {
  sv::Q2Player& shooter = r.s().players[0];
  sv::Q2Player& target = r.s().players[1];
  put(shooter, sh::kRangeMark);
  put(target, r.body ? sh::kRangeBody : sh::kRangeAway);
  shooter.health = 100;
  target.health = kBodyHealth;
  const sv::SqWeaponRow& row = sv::kSqWeapons[r.gun];
  if (row.per_shot > 0) shooter.body.ammo[static_cast<int>(row.ammo)] = 200;
}

// One host tick of 13 ms; the game's own frame is 100.
void frame(Range& r, bool held) {
  sh::Packet packets[2];
  r.sequence++;
  for (int c = 0; c < 2; c++) {
    packets[c].client = c;
    packets[c].sequence = r.sequence;
    for (sh::MoveCmd& m : packets[c].cmds) {
      m.msec = 13;
      if (c == 0 && held) m.buttons = sh::kButtonAttack;
    }
  }
  r.r.frame(packets, 2);
}

void step(Range& r, bool held, sh::RangeStep& out) {
  place(r);
  sv::Q2Server& s = r.s();
  const int64_t before = s.out.events_total;
  frame(r, held);
  out.time = s.level_time;
  out.damage = kBodyHealth - s.players[1].health;
  const auto& events = s.out.events;
  const int64_t first = s.out.events_total - static_cast<int64_t>(events.size());
  for (size_t k = static_cast<size_t>(before > first ? before - first : 0); k < events.size();
       k++) {
    const sv::NetEvent& ev = events[k];
    if (ev.kind == sv::EventKind::point_effect &&
        (ev.text == "te_gunshot" || ev.text == "te_shotgun"))
      out.rounds.push_back({ev.origin, {}});
    if (ev.kind == sv::EventKind::trail_effect && ev.text == "te_railtrail")
      out.rounds.push_back({{ev.values[0], ev.values[1], ev.values[2]}, {}});
  }
  // A missile in flight is read once, by its line, and taken away.
  if (r.body) return;
  for (sv::Q2Missile& m : s.missiles) {
    if (!m.live) continue;
    out.rounds.push_back({m.origin, m.velocity});
    m.live = false;
  }
}

bool arm(Range& r, int gun, bool body) {
  r.gun = gun;
  r.body = body;
  const sv::SqWeaponRow& row = sv::kSqWeapons[gun];
  if (row.item != nullptr) r.s().players[0].body.counts[sv::sq_item(row.item)] = 1;
  place(r);
  r.r.client_command(0, std::string("use ") + row.name);
  for (int i = 0; i < 400; i++) {  // 5 s: the last gun put away, this one up and idle
    place(r);
    frame(r, false);
  }
  const sv::SqHand& hand = r.s().players[0].hand;
  return hand.weapon == gun && hand.state == sv::SqHandState::ready;
}

bool open(Range& r, std::string& error) {
  r.map = sh::range_map(&error);
  if (r.map == nullptr) return false;
  r.r = sv::q2_runner(sv::make_q2_server({}));
  r.r.console("deathmatch 1");
  sv::MapSpec spec;
  spec.name = "range";
  spec.brushes = r.map;
  if (!r.r.start(spec, error)) return false;
  r.r.connect(0, "Ana", false, false);
  frame(r, false);
  put(r.s().players[0], {-100, 40, 24.125f});  // off both starts: a spawn on a player kills him
  r.r.connect(1, "Ben", false, false);
  return true;
}

void run(gl::Lab& lab) {
  Range r;
  std::string error;
  if (!open(r, error)) {
    lab.fail("Quake II's rules did not start on the range: " + error,
             "Run tests/shooters_edge_q2_fight_rules_test.cpp first; skill: shooter.");
    return;
  }
  sh::RangeHost host;
  host.arm = [&r](int gun, bool body) { return arm(r, gun, body); };
  host.step = [&r](bool held, sh::RangeStep& out) { step(r, held, out); };
  host.eye = sh::kRangeMark + sh::Vec3f{0, 0, 22};
  host.wall = sh::kRangeWall;
  host.step_time = 0.013;
  sh::labs::range_report(lab, "QUAKE II", kGuns, host,
                         "Read kQ2Arms in games/shooters_edge/q2/defs/q2_arms.hpp and fire in "
                         "q2/server/q2_fight_shots.cpp; skill: shooter.");
}

const gl::LabSpec kSpec = {
    "gun-range-q2",
    gl::LabKind::sim,
    "game:shooters_edge",
    "Quake II's deathmatch weapons as its rules fire them (games/shooters_edge/q2/server)",
    "shooter",
    "Do Quake II's guns fire as many rounds, as fast, as wide and as hard as the game's own?",
    sh::labs::range_flags(),
    "",
    run};
GE_LAB(kSpec);

}  // namespace
